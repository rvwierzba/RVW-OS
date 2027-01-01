/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     This PC, the Control Panel and the other folders of the system that are not on a disk
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System;
using System.Collections;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media.Imaging;
using Microsoft.Win32;
using Orbit;

namespace Rvw
{
    /* Their address in Orbit is "shell:" and the name that the shell parses. weave.cs calls the hooks from Orbit */
    public static class SystemPlaces
    {
        const string Prefix = "shell:";
        public const string Computer = "shell:::{20D04FE0-3AEA-1069-A2D8-08002B30309D}";
        const string ControlPanel = Computer + "\\::{21EC2020-3AEA-1069-A2DD-08002B30309D}";
        static readonly string[] ControlPanelIds = { "{21EC2020-3AEA-1069-A2DD-08002B30309D}", "{26EE0668-A00A-44D7-9371-BEB064C98683}",
                                                     "{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}" };
        const string RecycleBinId = "::{645FF040-5081-101B-9F08-00AA002F954E}";

        const uint SFGAO_FILESYSTEM = 0x40000000, SFGAO_FOLDER = 0x20000000;
        const uint NormalDisplay = 0, DesktopAbsoluteParsing = 0x80028000, FileSysPath = 0x80058000;

        [ComImport, Guid("000214E6-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IShellFolder
        {
            void ParseDisplayName();
            [PreserveSig] int EnumObjects(IntPtr owner, uint flags, out IEnumIDList items);
            [PreserveSig] int BindToObject(IntPtr item, IntPtr context, in Guid id, [MarshalAs(UnmanagedType.IUnknown)] out object folder);
            void BindToStorage();
            void CompareIDs();
            void CreateViewObject();
            [PreserveSig] int GetAttributesOf(uint count, in IntPtr item, ref uint attributes);
        }

        [ComImport, Guid("000214F2-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IEnumIDList
        {
            [PreserveSig] int Next(uint count, out IntPtr item, out uint fetched);
        }

        [ComImport, Guid("BCC18B79-BA16-442F-80C4-8A59C30C463B"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IShellItemImageFactory
        {
            [PreserveSig] int GetImage(SIZE size, int flags, out IntPtr bitmap);
        }

        [StructLayout(LayoutKind.Sequential)]
        struct SIZE { public int Width, Height; }

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct SHFILEINFO
        {
            public IntPtr Icon;
            public int Index;
            public uint Attributes;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string Name;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 80)] public string Type;
        }

        [StructLayout(LayoutKind.Sequential)]
        struct SHELLEXECUTEINFO
        {
            public int Size;
            public uint Mask;
            public IntPtr Window, Verb, File, Parameters, Directory;
            public int Show;
            public IntPtr Instance, Item, Class, Key;
            public uint HotKey;
            public IntPtr Icon, Process;
        }

        [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
        static extern int SHParseDisplayName(string name, IntPtr context, out IntPtr item, uint asked, out uint attributes);
        [DllImport("shell32.dll")] static extern int SHGetDesktopFolder(out IntPtr folder);
        [DllImport("shell32.dll")] static extern int SHGetNameFromIDList(IntPtr item, uint kind, out IntPtr name);
        [DllImport("shell32.dll")] static extern int SHCreateItemFromIDList(IntPtr item, in Guid id, [MarshalAs(UnmanagedType.IUnknown)] out object result);
        [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
        static extern IntPtr SHGetFileInfo(IntPtr item, uint attributes, ref SHFILEINFO info, int size, uint flags);
        [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern bool ShellExecuteEx(ref SHELLEXECUTEINFO info);
        [DllImport("shell32.dll")] static extern IntPtr ILCombine(IntPtr folder, IntPtr item);
        [DllImport("shell32.dll")] static extern bool ILRemoveLastID(IntPtr item);
        [DllImport("shell32.dll")] static extern uint ILGetSize(IntPtr item);
        [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr item);

        /* Not every name that the shell gives can be parsed again */
        static readonly ConcurrentDictionary<string, byte[]> known = new(StringComparer.OrdinalIgnoreCase);
        static readonly ConcurrentDictionary<string, string> names = new(StringComparer.OrdinalIgnoreCase);

        static readonly string fonts = Environment.GetFolderPath(Environment.SpecialFolder.Fonts);

        public static bool Is(string path) => path != null && path.StartsWith(Prefix, StringComparison.OrdinalIgnoreCase);

        static bool IsHere(Window window) => Is(PathOf(window));

        static string PathOf(Window window) => (Reach.Get(window, "current") as TabState)?.Path;

        /* The shell has one object for the desktop, and the runtime would tie it to the first thread that asks for it */
        public static object Own(IntPtr unknown)
        {
            object own = Marshal.GetUniqueObjectForIUnknown(unknown);

            Marshal.Release(unknown);
            return own;
        }

        /* The caller frees the item */
        public static IntPtr ItemOf(string path)
        {
            if (known.TryGetValue(path, out byte[] bytes))
            {
                IntPtr copy = Marshal.AllocCoTaskMem(bytes.Length);
                Marshal.Copy(bytes, 0, copy, bytes.Length);
                return copy;
            }
            /* What is not the name of a known folder is parsed without the prefix */
            string name = path == RecycleBin.Path ? RecycleBinId : Is(path) ? path[Prefix.Length..] : path;
            if (Is(path) && !name.StartsWith("::") && !name.StartsWith(@"\\") && name.IndexOf(':') != 1)
                name = path;
            return SHParseDisplayName(name, IntPtr.Zero, out IntPtr item, 0, out _) >= 0 ? item : IntPtr.Zero;
        }

        static string NameOf(IntPtr item, uint kind)
        {
            if (SHGetNameFromIDList(item, kind, out IntPtr text) < 0)
                return null;
            string name = Marshal.PtrToStringUni(text);
            Marshal.FreeCoTaskMem(text);
            return name;
        }

        static uint AttributesOf(IntPtr item)
        {
            const uint SHGFI_PIDL = 8, SHGFI_ATTRIBUTES = 0x800, SHGFI_ATTR_SPECIFIED = 0x20000;
            SHFILEINFO info = new() { Attributes = SFGAO_FILESYSTEM | SFGAO_FOLDER };

            return SHGetFileInfo(item, 0, ref info, Marshal.SizeOf<SHFILEINFO>(), SHGFI_PIDL | SHGFI_ATTRIBUTES | SHGFI_ATTR_SPECIFIED) != 0
                ? info.Attributes : 0;
        }

        /* The address of an item: a path when it is on a disk */
        static string AddressOf(IntPtr item, uint attributes)
        {
            if ((attributes & SFGAO_FILESYSTEM) != 0 && NameOf(item, FileSysPath) is { Length: > 0 } path)
                return path;
            string name = NameOf(item, DesktopAbsoluteParsing);
            if (name == RecycleBinId)
                return RecycleBin.Path;
            if (string.IsNullOrEmpty(name))
                return null;
            if (!name.StartsWith("::") && (attributes & SFGAO_FOLDER) != 0 && Directory.Exists(name))
                return name;
            name = Prefix + name;
            byte[] bytes = new byte[ILGetSize(item)];
            Marshal.Copy(item, bytes, 0, bytes.Length);
            known[name] = bytes;
            return name;
        }

        /* What the programs and the user write for a folder of the system, such as shell:ControlPanelFolder */
        public static string Resolve(string path)
        {
            if (path == null || !(Is(path) || path.StartsWith("::{")))
                return path;
            IntPtr item = ItemOf(path);
            if (item == IntPtr.Zero)
                return path;
            try
            {
                return AddressOf(item, AttributesOf(item)) ?? path;
            }
            finally
            {
                Marshal.FreeCoTaskMem(item);
            }
        }

        /* The folders of the shell only work in a thread of this kind */
        static T InApartment<T>(Func<T> work)
        {
            T result = default;
            Exception error = null;

            if (Thread.CurrentThread.GetApartmentState() == ApartmentState.STA)
                return work();
            Thread thread = new(() =>
            {
                try
                {
                    result = work();
                }
                catch (Exception e)
                {
                    error = e;
                }
            }) { IsBackground = true, Name = "SystemPlaces" };
            thread.SetApartmentState(ApartmentState.STA);
            thread.Start();
            thread.Join();
            return error == null ? result : throw error;
        }

        static void Set(FileItem file, string property, object value) =>
            typeof(FileItem).GetProperty(property, BindingFlags.Instance | BindingFlags.Public).GetSetMethod(true)
                .Invoke(file, new[] { value });

        static string TypeOf(IntPtr item)
        {
            const uint SHGFI_PIDL = 8, SHGFI_TYPENAME = 0x400;
            SHFILEINFO info = new();

            return SHGetFileInfo(item, 0, ref info, Marshal.SizeOf<SHFILEINFO>(), SHGFI_PIDL | SHGFI_TYPENAME) != 0 ? info.Type : "";
        }

        static string RoomOf(string drive)
        {
            try
            {
                DriveInfo info = new(drive);

                return info.IsReady ? " · " + Language.Translate(Fmt.Size(info.AvailableFreeSpace) + " free") : "";
            }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException or ArgumentException)
            {
                return "";
            }
        }

        static FileItem Entry(IntPtr item, bool inControlPanel)
        {
            uint attributes = AttributesOf(item);
            string name = NameOf(item, NormalDisplay);

            /* The parts of the Control Panel are programs, even where their files have a path */
            if (inControlPanel && (attributes & SFGAO_FOLDER) == 0)
                attributes &= ~SFGAO_FILESYSTEM;
            string address = AddressOf(item, attributes);
            /* The folder options are the ones of the old explorer */
            if (string.IsNullOrEmpty(name) || address == null || address.EndsWith("::{6DFD7C5C-2451-11D3-A299-00C04F8EF6AF}", StringComparison.OrdinalIgnoreCase))
                return null;
            FileItem file = Is(address) || address == RecycleBin.Path ? null : FileItem.TryFromPath(address);
            if (file == null)
            {
                file = new FileItem { FullPath = address };
                Set(file, "IsDir", true);
                Set(file, "Size", -1L);
                /* Orbit asks for a picture of its own for these */
                Set(file, "Attributes", FileAttributes.Directory | FileAttributes.ReadOnly);
            }
            else if (address.Length == 3)
                /* The root of a drive is hidden, as far as its attributes tell */
                Set(file, "Attributes", FileAttributes.Directory);
            file.Name = Is(address) ? Language.Translate(name) : name;
            if (file.IsDir)
                Set(file, "TypeName", TypeOf(item) + (address.Length == 3 && address[1] == ':' ? RoomOf(address) : ""));
            return file;
        }

        static List<FileItem> Read(string path)
        {
            const uint SHCONTF_FOLDERS = 0x20, SHCONTF_NONFOLDERS = 0x40;
            List<FileItem> files = new();
            IntPtr item = ItemOf(path);

            if (item == IntPtr.Zero)
                throw new DirectoryNotFoundException();
            try
            {
                Marshal.ThrowExceptionForHR(SHGetDesktopFolder(out IntPtr root));
                object desktop = Own(root);
                Marshal.ThrowExceptionForHR(((IShellFolder)desktop).BindToObject(item, IntPtr.Zero, typeof(IShellFolder).GUID, out object folder));
                if (((IShellFolder)folder).EnumObjects(IntPtr.Zero, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, out IEnumIDList items) != 0 || items == null)
                    return files;
                string name = NameOf(item, DesktopAbsoluteParsing) + path;
                bool panel = ControlPanelIds.Any(id => name.Contains(id, StringComparison.OrdinalIgnoreCase));
                while (items.Next(1, out IntPtr child, out uint fetched) == 0 && fetched == 1)
                {
                    IntPtr whole = ILCombine(item, child);
                    Marshal.FreeCoTaskMem(child);
                    if (Entry(whole, panel) is FileItem file && files.All(f => f.FullPath != file.FullPath))
                        files.Add(file);
                    Marshal.FreeCoTaskMem(whole);
                }
                return files;
            }
            finally
            {
                Marshal.FreeCoTaskMem(item);
            }
        }

        static readonly string desktop = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
        static readonly string[] desktopIcons = { Computer, ControlPanel, RecycleBin.Path };
        [ThreadStatic] static bool reading;

        static bool IsDesktop(string path) => path != null && string.Equals(path.TrimEnd('\\'), desktop, StringComparison.OrdinalIgnoreCase);

        /* The icons of the system, which also stand among the files of the desktop */
        static bool IsIcon(FileItem file) => Is(file.FullPath) || file.FullPath == RecycleBin.Path;

        /* Where the user chose what the desktop shows, and where the system says what it shows at first */
        static bool IsOnDesktop(string id)
        {
            const string Hidden = @"Software\Microsoft\Windows\CurrentVersion\Explorer\HideDesktopIcons\NewStartPanel";

            foreach (RegistryKey root in new[] { Registry.CurrentUser, Registry.LocalMachine })
            {
                using RegistryKey key = root.OpenSubKey(Hidden);
                if (key?.GetValue(id) is int hidden)
                    return hidden == 0;
            }
            return true;
        }

        static List<FileItem> ReadDesktop(string path)
        {
            List<FileItem> files = new();

            foreach (string icon in desktopIcons)
            {
                IntPtr item = ItemOf(icon);
                if (item == IntPtr.Zero)
                    continue;
                string name = NameOf(item, DesktopAbsoluteParsing) ?? "";
                int at = name.LastIndexOf("::{", StringComparison.Ordinal);
                bool shown = icon == ControlPanel ? IsOnDesktop("{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}") : at >= 0 && IsOnDesktop(name[(at + 2)..]);
                if (shown && Entry(item, false) is FileItem file)
                    files.Add(file);
                Marshal.FreeCoTaskMem(item);
            }
            reading = true;
            try
            {
                MethodInfo read = typeof(FileItem).Assembly.GetType("Orbit.MainWindow").GetMethod("Enumerate", BindingFlags.Static | BindingFlags.NonPublic);
                files.AddRange((List<FileItem>)read.Invoke(null, BindingFlags.DoNotWrapExceptions, null, new object[] { path }, null));
                /* What the programs put there for all the users */
                string common = Environment.GetFolderPath(Environment.SpecialFolder.CommonDesktopDirectory);
                if (Directory.Exists(common) && !IsDesktop(common))
                    files.AddRange((List<FileItem>)read.Invoke(null, BindingFlags.DoNotWrapExceptions, null, new object[] { common }, null));
            }
            finally
            {
                reading = false;
            }
            return files;
        }

        /* What is done to files leaves the icons of the system out. True when nothing else is selected */
        static bool OnlyIcons(Window window)
        {
            if (!IsDesktop(PathOf(window)) || Reach.Invoke(window, "Selected") is not List<FileItem> files || !files.Any(IsIcon))
                return false;
            if (files.All(IsIcon))
                return true;
            foreach (FileItem file in files.Where(IsIcon))
                (Reach.Get(window, "ActiveList") as ListBox)?.SelectedItems.Remove(file);
            return false;
        }

        /* Hooks. The ones that return true replace what Orbit does */

        public static bool Tag(string path, out bool result) => result = Is(path);

        public static bool List(string path, out List<FileItem> files)
        {
            files = Is(path) ? InApartment(() => Read(path)) : !reading && IsDesktop(path) ? InApartment(() => ReadDesktop(path)) : null;
            return files != null;
        }

        public static bool Display(string path, out string name)
        {
            if (!Is(path))
            {
                name = null;
                return false;
            }
            name = names.GetOrAdd(path, _ => InApartment(() =>
            {
                IntPtr item = ItemOf(path);
                string text = item == IntPtr.Zero ? null : Language.Translate(NameOf(item, NormalDisplay));
                Marshal.FreeCoTaskMem(item);
                return text ?? path;
            }));
            return true;
        }

        public static bool Parent(string path, out string parent)
        {
            parent = null;
            if (!Is(path))
            {
                /* The drives are in This PC */
                bool drive = path is { Length: 3 } && path[1] == ':';
                parent = drive ? Computer : null;
                return drive;
            }
            if (string.Equals(path, Computer, StringComparison.OrdinalIgnoreCase))
                return true;
            parent = InApartment(() =>
            {
                IntPtr item = ItemOf(path);
                if (item == IntPtr.Zero)
                    return Computer;
                ILRemoveLastID(item);
                string address = ILGetSize(item) > 2 ? AddressOf(item, AttributesOf(item)) : null;
                Marshal.FreeCoTaskMem(item);
                return address ?? Computer;
            });
            return true;
        }

        public static bool Picture(string path, int size, int flags, out BitmapSource picture)
        {
            picture = null;
            if (!Is(path) && path != RecycleBin.Path)
            {
                /* The shell has the fonts by their names there, not by their files */
                if (!string.Equals(Path.GetDirectoryName(path), fonts, StringComparison.OrdinalIgnoreCase))
                    return false;
                Assembly orbit = typeof(FileItem).Assembly;
                object file = typeof(IconService).GetMethod("Stub", BindingFlags.Static | BindingFlags.NonPublic)
                    .Invoke(null, new object[] { Path.GetExtension(path), false });
                picture = file == null ? null : orbit.GetType("Orbit.Native").GetMethod("GetShellImage")
                    .Invoke(null, new[] { file, size, flags }) as BitmapSource;
                return true;
            }
            IntPtr item = ItemOf(path);
            if (item == IntPtr.Zero)
                return true;
            try
            {
                if (SHCreateItemFromIDList(item, typeof(IShellItemImageFactory).GUID, out object result) >= 0 &&
                    result is IShellItemImageFactory factory &&
                    factory.GetImage(new SIZE { Width = size, Height = size }, flags, out IntPtr bitmap) >= 0 && bitmap != IntPtr.Zero)
                {
                    picture = typeof(FileItem).Assembly.GetType("Orbit.Native").GetMethod("FromHBitmap", BindingFlags.Static | BindingFlags.NonPublic)
                        .Invoke(null, new object[] { bitmap }) as BitmapSource;
                    DeleteObject(bitmap);
                }
            }
            finally
            {
                Marshal.FreeCoTaskMem(item);
            }
            return true;
        }

        /* The pictures of these do not come from an icon pack */
        public static bool Pack(FileItem file, bool _, out bool result)
        {
            result = false;
            return IsIcon(file);
        }

        /* A part of the Control Panel that starts a program says so in its class */
        static bool StartsProgram(string path)
        {
            int at = path.LastIndexOf("::{", StringComparison.Ordinal);

            if (at < 0 || path.IndexOf('}', at) is var end && end < 0)
                return false;
            using RegistryKey command = Registry.ClassesRoot.OpenSubKey($@"CLSID\{path[(at + 2)..(end + 1)]}\shell\open\command");
            return command != null;
        }

        static void Execute(Window window, string path, string verb)
        {
            const uint SEE_MASK_INVOKEIDLIST = 0xC, SEE_MASK_ASYNCOK = 0x100000;
            IntPtr item = ItemOf(path);

            if (item == IntPtr.Zero)
                return;
            SHELLEXECUTEINFO info = new()
            {
                Size = Marshal.SizeOf<SHELLEXECUTEINFO>(), Mask = SEE_MASK_INVOKEIDLIST | SEE_MASK_ASYNCOK,
                Window = new WindowInteropHelper(window).Handle, Item = item, Show = 1, Verb = Marshal.StringToHGlobalUni(verb)
            };
            ShellExecuteEx(ref info);
            Marshal.FreeHGlobal(info.Verb);
            Marshal.FreeCoTaskMem(item);
        }

        static void Open(Window window, string path, bool newTab)
        {
            IntPtr item = ItemOf(path);
            bool folder = item != IntPtr.Zero && (AttributesOf(item) & SFGAO_FOLDER) != 0 && !StartsProgram(path);

            Marshal.FreeCoTaskMem(item);
            if (!folder)
                Execute(window, path, null);
            else if (newTab)
                Reach.Call(window, "AddTab", path, true);
            else
                Reach.Call(window, "Navigate", path, null, true, false);
        }

        public static bool OpenItems(Window window, List<FileItem> files, bool newTab)
        {
            if (!files.Any(f => Is(f.FullPath)))
                return false;
            foreach (FileItem file in files.Where(f => Is(f.FullPath)))
                Open(window, file.FullPath, newTab || files.Count > 1);
            List<FileItem> others = files.Where(f => !Is(f.FullPath)).ToList();
            if (others.Count > 0)
                Reach.Call(window, "OpenItems", others, true);
            return true;
        }

        /* The files of the user can be changed there; what the system shows cannot */
        public static bool Block(Window window) => IsHere(window) || OnlyIcons(window);
        public static bool Block(Window window, bool _) => IsHere(window) || OnlyIcons(window);
        public static bool Block(Window window, ListBox _, string[] files) => IsHere(window) || files.Any(f => Is(f) || f == RecycleBin.Path);

        /* Nothing can be put into them */
        public static bool Drop(Window _, DragEventArgs e, string[] __, out FileItem over, out string target)
        {
            over = null;
            target = null;
            return (e.OriginalSource as FrameworkElement)?.DataContext is FileItem file && IsIcon(file);
        }

        public static bool Properties(Window window)
        {
            bool icon = OnlyIcons(window);
            if (!(icon || IsHere(window)) || Reach.Invoke(window, "Selected") is not List<FileItem> { Count: 1 } files || !IsIcon(files[0]))
                return IsHere(window) && Reach.Invoke(window, "Selected") is List<FileItem> { Count: 0 };
            Execute(window, files[0].FullPath, "properties");
            return true;
        }

        public static bool Menu(Window window, ListBox list, UIElement anchor)
        {
            if (!IsHere(window) && !OnlyIcons(window))
                return false;
            if (Reach.Invoke(window, "Selected") is List<FileItem> { Count: > 0 } files)
            {
                SystemMenu.Show(window, files.Select(f => f.FullPath).ToList());
                return true;
            }
            Popup(window, list, SystemItems.Item(window, "Refresh", "\uE72C", () => Refresh(window)));
            return true;
        }

        public static bool SideMenu(Window window, object sender, MouseButtonEventArgs e)
        {
            if (sender is not FrameworkElement { Tag: SideItem side } || !Is(side.Path))
                return false;
            e.Handled = true;
            Popup(window, (UIElement)sender, SystemItems.Item(window, "Open", "\uE8E5", () => Open(window, side.Path, false)),
                  SystemItems.Item(window, "Open in new tab", "\uE8A7", () => Open(window, side.Path, true)));
            return true;
        }

        static void Popup(Window window, UIElement target, params MenuItem[] items)
        {
            ContextMenu menu = new() { PlacementTarget = target, Placement = PlacementMode.MousePoint };

            foreach (MenuItem item in items)
                menu.Items.Add(item);
            menu.IsOpen = true;
        }

        static void Refresh(Window window) => Reach.Call(window, "LoadCurrent", null, true);

        /* A drive came or went */
        public static void DrivesChanged(Window window)
        {
            Reach.Call(window, "RefreshDrives");
            if (string.Equals(PathOf(window), Computer, StringComparison.OrdinalIgnoreCase))
                Refresh(window);
        }

        /* These run after Orbit */

        public static void Sidebar(Window window)
        {
            if (Reach.Get(window, "Places") is not ObservableCollection<SideItem> places)
                return;
            void Add(int at, string glyph, string path)
            {
                if (Display(path, out string name) && !Is(name))
                    places.Insert(Math.Clamp(at, 0, places.Count), new SideItem { Name = name, Glyph = glyph, Path = path, Kind = "place", ToolTipText = name });
            }

            int bin = places.ToList().FindIndex(p => p.Kind == "recycle");
            Add(bin < 0 ? places.Count : bin, "\uE713", Resolve(ControlPanel));
            Add(1, "\uE977", Computer);
        }

        public static void Chrome(Window window)
        {
            if (Reach.Get(window, "Crumbs") is not ObservableCollection<Crumb> crumbs || PathOf(window) is not string path)
                return;
            if (!Is(path))
            {
                if (path.Length > 2 && path[1] == ':' && Display(Computer, out string computer))
                    crumbs.Insert(0, new Crumb { Name = computer, Path = Computer });
                return;
            }
            crumbs.Clear();
            for (string part = path; part != null && crumbs.Count < 16; part = Parent(part, out string up) ? up : null)
                crumbs.Insert(0, new Crumb { Name = Display(part, out string name) ? name : part, Path = part, IsLast = part == path });
        }

        public static void Commands(Window window)
        {
            if (!IsHere(window) && !(IsDesktop(PathOf(window)) && Reach.Invoke(window, "Selected") is List<FileItem> { Count: > 0 } files && files.All(IsIcon)))
                return;
            foreach (string name in new[] { "CmdCut", "CmdCopy", "CmdRename", "CmdShare", "CmdDelete" })
            {
                if (window.FindName(name) is UIElement button)
                    button.IsEnabled = false;
            }
        }

        public static void Status(Window window)
        {
            if (IsHere(window) && window.FindName("EmptyText") is TextBlock text && text.Text == Language.Translate("Nothing has this tag yet"))
                text.Text = "This folder is empty";
        }
    }
}
