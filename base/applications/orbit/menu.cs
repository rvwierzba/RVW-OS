/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Antivirus, WinRVW and the menu of the system in the menus of Orbit
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Interop;
using System.Windows.Media;

namespace Rvw
{
    internal static class SystemItems
    {
        const string Guard = "rvwguard.exe", Archiver = "winrvw.exe";

        [DllImport("shlwapi.dll", CharSet = CharSet.Unicode)]
        static extern int SHLoadIndirectString(string source, StringBuilder text, int size, IntPtr reserved);

        public static void Install() =>
            EventManager.RegisterClassHandler(typeof(ContextMenu), ContextMenu.OpenedEvent, new RoutedEventHandler(OnMenu));

        static string Program(string name) => Path.Combine(Environment.SystemDirectory, name);

        /* The text of the item before its translation */
        static string TextOf(object item) =>
            item is MenuItem { Header: TextBlock block } ? block.ReadLocalValue(TextBlock.TextProperty) as string : null;

        /* What the verb of the administrator exists for */
        static bool IsProgram(string path) =>
            Path.GetExtension(path).ToLowerInvariant() is ".exe" or ".com" or ".bat" or ".cmd" or ".msi" or ".ps1" ||
            (path.EndsWith(".lnk", StringComparison.OrdinalIgnoreCase) && Target(path) is string target && IsProgram(target));

        static string Target(string link)
        {
            try
            {
                dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));

                return (string)shell.CreateShortcut(link).TargetPath is { Length: > 0 } target &&
                       !target.EndsWith(".lnk", StringComparison.OrdinalIgnoreCase) ? target : null;
            }
            catch (Exception e) when (e is COMException or ArgumentException or UnauthorizedAccessException)
            {
                return null;
            }
        }

        static void RunAsAdministrator(string path)
        {
            ProcessStartInfo start = new(path) { UseShellExecute = true, Verb = "runas", WorkingDirectory = Path.GetDirectoryName(path) };

            switch (Path.GetExtension(path).ToLowerInvariant())
            {
                case ".msi":
                    start.FileName = Program("msiexec.exe");
                    start.Arguments = $"/i \"{path}\"";
                    break;
                case ".ps1":
                    start.FileName = "pwsh.exe";
                    start.Arguments = $"-NoExit -ExecutionPolicy Bypass -File \"{path}\"";
                    break;
            }
            try
            {
                Process.Start(start)?.Dispose();
            }
            catch (System.ComponentModel.Win32Exception)
            {
                /* The user said no */
            }
        }

        static void AddRun(Window window, ContextMenu menu, List<string> paths)
        {
            object open = menu.Items.Cast<object>().FirstOrDefault(i => TextOf(i) == "Open");

            if (open == null || paths.Count != 1 || !File.Exists(paths[0]) || !IsProgram(paths[0]))
                return;
            ((TextBlock)((MenuItem)open).Header).Text = "Run";
            menu.Items.Insert(menu.Items.IndexOf(open) + 1,
                              Item(window, "Run as administrator", "\uEA18", () => RunAsAdministrator(paths[0])));
        }

        static void OnMenu(object sender, RoutedEventArgs e)
        {
            ContextMenu menu = (ContextMenu)sender;
            object explorer = menu.Items.Cast<object>().FirstOrDefault(i => TextOf(i) is "Show in Explorer" or "Open in Explorer");

            if (explorer == null || Application.Current.MainWindow is not Window window)
                return;
            List<string> paths = PathsOf(window, menu);
            int at = menu.Items.IndexOf(explorer);
            /* The file explorer that this command opens is Orbit itself */
            menu.Items.RemoveAt(at);
            if (paths.Count == 0)
                return;
            AddRun(window, menu, paths);
            at = Math.Min(at + (menu.Items.Cast<object>().Any(i => TextOf(i) == "Run as administrator") ? 1 : 0), menu.Items.Count);

            List<Control> items = new();
            if (paths.Count == 1 && File.Exists(Program(Guard)))
                items.Add(Item(window, Label(Guard, 123), "\uEA18", () => Run(Guard, "/scan", paths[0])));
            if (paths.Count == 1 && Path.GetPathRoot(paths[0]) != paths[0] && File.Exists(Program(Archiver)))
                items.Add(Item(window, Label(Archiver, 620), "\uE7B8", () => Run(Archiver, "/add", paths[0])));
            items.Add(Item(window, "More options of the system", "\uE712", () => SystemMenu.Show(window, paths)));
            foreach (Control item in items)
                menu.Items.Insert(at++, item);
        }

        static List<string> PathsOf(Window window, ContextMenu menu)
        {
            List<string> paths = new();

            if (menu.PlacementTarget is FrameworkElement { Tag: Orbit.SideItem side })
                paths.Add(side.Path);
            else if (Reach.Invoke(window, "Selected") is IEnumerable selected)
                paths.AddRange(selected.OfType<Orbit.FileItem>().Select(f => f.FullPath));
            if (paths.Count == 0 && Reach.Get(window, "current") is Orbit.TabState tab)
                paths.Add(tab.Path);
            return paths.Where(p => File.Exists(p) || Directory.Exists(p)).ToList();
        }

        static string Label(string program, int text)
        {
            StringBuilder label = new(256);

            return SHLoadIndirectString("@" + Program(program) + ",-" + text, label, label.Capacity, IntPtr.Zero) == 0
                ? label.ToString().Replace("&", "") : program;
        }

        static MenuItem Item(Window window, string text, string glyph, Action action)
        {
            MenuItem item = new()
            {
                Header = new TextBlock { Text = text },
                Icon = new TextBlock
                {
                    Text = glyph,
                    FontFamily = (FontFamily)window.FindResource("IconFont"),
                    FontSize = 14,
                    HorizontalAlignment = HorizontalAlignment.Center
                }
            };

            item.Click += (_, _) => window.Dispatcher.BeginInvoke(action);
            return item;
        }

        static void Run(string program, string option, string path)
        {
            ProcessStartInfo start = new(Program(program)) { UseShellExecute = false };

            start.ArgumentList.Add(option);
            start.ArgumentList.Add(path);
            Process.Start(start)?.Dispose();
        }
    }

    /* The menu that the programs of the user add their commands to */
    internal static class SystemMenu
    {
        [ComImport, Guid("000214E6-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IShellFolder
        {
            void ParseDisplayName();
            void EnumObjects();
            void BindToObject();
            void BindToStorage();
            void CompareIDs();
            void CreateViewObject();
            void GetAttributesOf();
            [PreserveSig]
            int GetUIObjectOf(IntPtr owner, int count, [MarshalAs(UnmanagedType.LPArray, SizeParamIndex = 1)] IntPtr[] items, in Guid id,
                              IntPtr reserved, [MarshalAs(UnmanagedType.IUnknown)] out object result);
        }

        [ComImport, Guid("000214F4-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IContextMenu2
        {
            [PreserveSig] int QueryContextMenu(IntPtr menu, uint index, uint first, uint last, uint flags);
            [PreserveSig] int InvokeCommand(ref CMINVOKECOMMANDINFO info);
            [PreserveSig] int GetCommandString(UIntPtr command, uint type, IntPtr reserved, IntPtr name, uint size);
            [PreserveSig] int HandleMenuMsg(uint message, IntPtr wParam, IntPtr lParam);
        }

        [StructLayout(LayoutKind.Sequential)]
        struct CMINVOKECOMMANDINFO
        {
            public int Size, Mask;
            public IntPtr Window, Verb, Parameters, Directory;
            public int Show, HotKey;
            public IntPtr Icon;
        }

        [StructLayout(LayoutKind.Sequential)]
        struct POINT { public int X, Y; }

        [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
        static extern int SHParseDisplayName(string name, IntPtr context, out IntPtr item, uint asked, out uint attributes);
        [DllImport("shell32.dll")]
        static extern int SHBindToParent(IntPtr item, in Guid id, [MarshalAs(UnmanagedType.IUnknown)] out object folder, out IntPtr child);
        [DllImport("user32.dll")] static extern IntPtr CreatePopupMenu();
        [DllImport("user32.dll")] static extern bool DestroyMenu(IntPtr menu);
        [DllImport("user32.dll")] static extern bool GetCursorPos(out POINT point);
        [DllImport("user32.dll")] static extern int TrackPopupMenuEx(IntPtr menu, uint flags, int x, int y, IntPtr window, IntPtr area);

        /* Folders only answer to the first version of the interface */
        static readonly Guid ContextMenuId = new("000214E4-0000-0000-C000-000000000046");
        static IContextMenu2 open;

        public static void Show(Window window, List<string> paths)
        {
            const uint First = 1, Last = 0x7FFF, CMF_NORMAL = 0, TPM_RETURNCMD = 0x100, TPM_RIGHTBUTTON = 2;
            IntPtr owner = new WindowInteropHelper(window).Handle, menu = IntPtr.Zero;
            HwndSource source = HwndSource.FromHwnd(owner);
            List<IntPtr> items = new();
            List<IntPtr> children = new();
            object folder = null, result = null;

            try
            {
                foreach (string path in paths)
                {
                    if (SHParseDisplayName(path, IntPtr.Zero, out IntPtr item, 0, out _) < 0)
                        continue;
                    items.Add(item);
                    /* One menu serves the items of one folder */
                    if (SHBindToParent(item, typeof(IShellFolder).GUID, out object parent, out IntPtr child) < 0)
                        continue;
                    folder ??= parent;
                    children.Add(child);
                }
                if (folder is not IShellFolder shell || children.Count == 0 ||
                    shell.GetUIObjectOf(owner, children.Count, children.ToArray(), ContextMenuId, IntPtr.Zero, out result) < 0 ||
                    result is not IContextMenu2 commands)
                    return;
                menu = CreatePopupMenu();
                if (commands.QueryContextMenu(menu, 0, First, Last, CMF_NORMAL) < 0 || !GetCursorPos(out POINT point))
                    return;
                open = commands;
                source?.AddHook(OnMessage);
                int command = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.X, point.Y, owner, IntPtr.Zero);
                if (command >= First)
                {
                    CMINVOKECOMMANDINFO info = new()
                    {
                        Size = Marshal.SizeOf<CMINVOKECOMMANDINFO>(), Window = owner, Verb = (IntPtr)(command - First), Show = 1
                    };
                    commands.InvokeCommand(ref info);
                }
            }
            finally
            {
                open = null;
                source?.RemoveHook(OnMessage);
                if (menu != IntPtr.Zero)
                    DestroyMenu(menu);
                foreach (IntPtr item in items)
                    Marshal.FreeCoTaskMem(item);
            }
        }

        /* The commands fill their submenus and draw their pictures themselves */
        static IntPtr OnMessage(IntPtr hwnd, int message, IntPtr wParam, IntPtr lParam, ref bool handled)
        {
            const int WM_DRAWITEM = 0x2B, WM_MEASUREITEM = 0x2C, WM_INITMENUPOPUP = 0x117;

            if (open != null && (message is WM_DRAWITEM or WM_MEASUREITEM or WM_INITMENUPOPUP))
                handled = open.HandleMenuMsg((uint)message, wParam, lParam) >= 0;
            return IntPtr.Zero;
        }
    }
}
