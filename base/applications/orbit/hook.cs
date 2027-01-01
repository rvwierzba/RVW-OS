/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Fit Orbit into the system: window buttons, theme, language and one window with tabs
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System;
using System.Collections;
using System.IO;
using System.IO.Pipes;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Microsoft.Win32;

/* The runtime looks for this name, outside of any namespace */
internal static class StartupHook
{
    public static void Initialize()
    {
        string[] args = Environment.GetCommandLineArgs().Skip(1).ToArray();

        if (args.Contains("--uninstall"))
            Environment.Exit(0);
        int edit = Array.IndexOf(args, "--edit");
        if (edit >= 0)
        {
            Rvw.Editor.Start(edit + 1 < args.Length ? args[edit + 1] : null);
            Environment.Exit(0);
        }
        try
        {
            if (Rvw.Single.Forward(args))
                Environment.Exit(0);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or TimeoutException)
        {
        }
        Rvw.Single.Listen();
        if (args.Contains("--background"))
            Rvw.Warm.Start();
        Rvw.Look.Start();
    }
}

namespace Rvw
{
    internal static class Look
    {
        public const string ThemeName = "RVW OS";
        const string Personalize = @"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize";
        static readonly string[] Titled = { "ConnectDialog", "ConvertWindow", "LockWindow", "PropertiesWindow",
                                            "SettingsWindow", "SpaceWindow", "MainWindow" };
        const string Name = "Orbit Explorer";
        static bool light;
        static int maximizeMessage;

        /* The menus and dialogs of the system follow its theme only in programs that ask for it */
        [DllImport("user32.dll")]
        static extern bool UserUseSystemColorScheme(bool use);

        [DllImport("uxtheme.dll", EntryPoint = "#135")]
        static extern int SetPreferredAppMode(int allowDark);

        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern int RegisterWindowMessage(string name);

        /* The picture of an icon that is closest to a size */
        public static ImageSource Picture(string icon, int size)
        {
            using Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(icon);
            BitmapDecoder decoder = BitmapDecoder.Create(stream, BitmapCreateOptions.None, BitmapCacheOption.OnLoad);
            double scale = SystemParameters.PrimaryScreenHeight > 0 && Application.Current?.MainWindow is Window window
                ? VisualTreeHelper.GetDpi(window).DpiScaleX : 1;

            return decoder.Frames.OrderBy(f => f.PixelWidth).FirstOrDefault(f => f.PixelWidth >= size * scale) ??
                   decoder.Frames.OrderBy(f => f.PixelWidth).Last();
        }

        public static void Start()
        {
            DrawInMemory();
            light = SystemIsLight();
            FirstSettings();
            SetTheme();
            FollowColors();
            Orbit.Themes.Changed += Buttons.Install;
            Language.Install();
            SystemItems.Install();
            EventManager.RegisterClassHandler(typeof(Window), FrameworkElement.LoadedEvent, new RoutedEventHandler(OnLoaded));
        }

        /* The pictures that a graphics card makes for a window come back to the memory before they are composed, and
           that costs more than drawing them there. On a very large screen the card is still ahead */
        public static void DrawInMemory()
        {
            const double Large = 2560 * 1600;

            if (SystemParameters.VirtualScreenWidth * SystemParameters.VirtualScreenHeight <= Large)
                RenderOptions.ProcessRenderMode = RenderMode.SoftwareOnly;
        }

        /* Without a card, a wide soft shadow is made again for each picture of what is over it */
        static void DropShadows(Window window)
        {
            foreach (string name in new[] { "PreviewCard", "SearchCard" })
            {
                if (RenderOptions.ProcessRenderMode == RenderMode.SoftwareOnly && window.FindName(name) is UIElement card)
                    card.Effect = null;
            }
        }

        static void FollowColors()
        {
            SetPreferredAppMode(1);
            try
            {
                UserUseSystemColorScheme(true);
            }
            catch (EntryPointNotFoundException)
            {
            }
        }

        static bool SystemIsLight() => Registry.GetValue(Personalize, "AppsUseLightTheme", 0) is int value && value != 0;

        /* A new window starts clean, as the file explorer always did. The user can change it in the settings of Orbit */
        static void FirstSettings()
        {
            string folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "Orbit");
            string file = Path.Combine(folder, "settings.json");

            if (File.Exists(file))
                return;
            try
            {
                Directory.CreateDirectory(folder);
                File.WriteAllText(file, "{ \"RestoreTabs\": false, \"IconPack\": \"system\" }");
            }
            catch (Exception e) when (e is IOException or UnauthorizedAccessException)
            {
            }
        }

        /* The first entry is also what Orbit falls back to for a theme it does not know */
        static void SetTheme()
        {
            Orbit.ThemeDef theme = light
                ? new Orbit.ThemeDef(ThemeName, "Follows the system: light", true,
                    "#FFFFFF", "#F3F5F8", "#E6EAF0", "#E4E8EE", "#D3D9E1", "#B3BCC8", "#1B1F24", "#5A636E", "#0B69C7", "#4C94DC")
                : new Orbit.ThemeDef(ThemeName, "Follows the system: dark", false,
                    "#12181F", "#11161E", "#0C1016", "#1F2832", "#2B3643", "#43505F", "#F6F6F7", "#BDBEC0", "#79BAFF", "#8BC7FF");

            Orbit.Themes.All[0] = theme;
            Orbit.Themes.Groups[0].Items[0] = theme;
        }

        static void OnLoaded(object sender, RoutedEventArgs e)
        {
            Window window = (Window)sender;

            if (!Titled.Contains(window.GetType().Name))
                return;
            window.Icon = Picture("orbit.ico", 256);
            if (!Warm.Unseen)
                KeepOnScreen(window);
            Buttons.Refresh(window);
            Round(window);
            if (window.GetType().Name == "MainWindow")
            {
                HwndSource.FromHwnd(new WindowInteropHelper(window).Handle)?.AddHook(OnMessage);
                Dialogs.Install();
                maximizeMessage = RegisterWindowMessage("RvwIsOverMaximizeButton");
                Rename(window);
                Warm.Loaded(window);
                DropShadows(window);
                window.StateChanged += (_, _) => Round(window);
                Single.Begin(window, Environment.GetCommandLineArgs().Skip(1).ToArray());
            }
            else if (window.GetType().Name == "SettingsWindow")
            {
                /* Orbit is updated together with the system */
                foreach (string name in new[] { "UpdatesHeader", "UpdatesRow" })
                {
                    if (window.FindName(name) is UIElement part)
                        part.Visibility = Visibility.Collapsed;
                }
            }
        }

        /* The name and the folder icon of the system instead of the ones of Orbit */
        static void Rename(Window window)
        {
            System.ComponentModel.DependencyPropertyDescriptor title =
                System.ComponentModel.DependencyPropertyDescriptor.FromProperty(Window.TitleProperty, typeof(Window));
            void Follow()
            {
                if (window.Title.EndsWith("Orbit"))
                    window.Title += " Explorer";
            }

            title.AddValueChanged(window, (_, _) => Follow());
            Follow();
            if (window.FindName("TitleIcon") is not Canvas old || old.Parent is not StackPanel panel)
                return;
            panel.Children.Insert(panel.Children.IndexOf(old), new Image
            {
                Source = Picture("orbit.ico", 26), Width = 26, Height = 26, Margin = new Thickness(0, 0, 10, 0),
                VerticalAlignment = VerticalAlignment.Center
            });
            old.Visibility = Visibility.Collapsed;
            foreach (TextBlock text in panel.Children.OfType<TextBlock>())
            {
                text.Text = Name;
                text.TextTrimming = TextTrimming.CharacterEllipsis;
            }
        }

        static bool IsOverMaximize(Window window, IntPtr position)
        {
            Point point = new((short)((long)position & 0xFFFF), (short)(((long)position >> 16) & 0xFFFF));

            return (window.FindName("MaxBtn") ?? (window.Content as FrameworkElement)?.FindName("MaxBtn")) is Button { IsVisible: true } button &&
                   new Rect(button.RenderSize).Contains(button.PointFromScreen(point));
        }

        public static void KeepOnScreen(Window window)
        {
            Rect area = SystemParameters.WorkArea;

            if (window.WindowState != WindowState.Normal || double.IsNaN(window.Left) || double.IsNaN(window.Top))
                return;
            if (window.ResizeMode is ResizeMode.CanResize or ResizeMode.CanResizeWithGrip)
            {
                if (window.ActualWidth > area.Width - 48)
                    window.Width = Math.Max(window.MinWidth, area.Width - 48);
                if (window.ActualHeight > area.Height - 32)
                    window.Height = Math.Max(window.MinHeight, area.Height - 32);
            }
            double width = double.IsNaN(window.Width) ? window.ActualWidth : window.Width;
            double height = double.IsNaN(window.Height) ? window.ActualHeight : window.Height;
            window.Left = Math.Max(area.Left, Math.Min(window.Left, area.Right - width));
            window.Top = Math.Max(area.Top, Math.Min(window.Top, area.Bottom - height));
            if (width > area.Width - 60)
                window.Left = area.Left + (area.Width - width) / 2;
            if (height > area.Height - 40)
                window.Top = area.Top + (area.Height - height) / 2;
        }

        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern bool SetProp(IntPtr window, string name, IntPtr value);

        /* The compositor rounds windows without a system caption only when they ask for it */
        public static void Round(Window window)
        {
            const string CornerRadius = "LiberNT.Dwm.CornerRadius";
            double radius = window.WindowState == WindowState.Normal ? 7 * VisualTreeHelper.GetDpi(window).DpiScaleX : 0;

            SetProp(new WindowInteropHelper(window).Handle, CornerRadius, (IntPtr)(int)radius);
        }

        /* The window of the editor follows the theme and answers for its maximize button too */
        public static void Follow(Window window)
        {
            maximizeMessage = RegisterWindowMessage("RvwIsOverMaximizeButton");
            HwndSource.FromHwnd(new WindowInteropHelper(window).Handle)?.AddHook(OnMessage);
            KeepOnScreen(window);
        }

        static IntPtr OnMessage(IntPtr hwnd, int message, IntPtr wParam, IntPtr lParam, ref bool handled)
        {
            const int WM_SETTINGCHANGE = 0x1A, WM_DEVICECHANGE = 0x219;

            if (message == maximizeMessage && maximizeMessage != 0)
            {
                handled = true;
                return HwndSource.FromHwnd(hwnd)?.RootVisual is Window over && IsOverMaximize(over, lParam) ? 1 : 0;
            }
            if (message == WM_DEVICECHANGE && Application.Current.MainWindow is { IsLoaded: true } main && !Editor.IsOpen)
                main.Dispatcher.BeginInvoke(() => SystemPlaces.DrivesChanged(main));
            if (message == WM_SETTINGCHANGE && SystemIsLight() != light)
            {
                light = !light;
                FollowColors();
                SetTheme();
                if (Editor.IsOpen)
                    Orbit.Themes.Apply(ThemeName, 0);
                else if (Orbit.Themes.Current.Name == ThemeName && Application.Current.MainWindow is Window window)
                    Reach.Call(window, "ApplyTheme", ThemeName, Reach.Setting<bool>("Translucent"));
            }
            return IntPtr.Zero;
        }
    }

    /* Orbit keeps most of its members private */
    internal static class Reach
    {
        const BindingFlags All = BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic;

        public static void Call(object target, string name, params object[] args) =>
            target.GetType().GetMethod(name, All)?.Invoke(target, args);

        public static object Invoke(object target, string name) =>
            target.GetType().GetMethod(name, All, Type.EmptyTypes)?.Invoke(target, null);

        public static object Get(object target, string name) =>
            target.GetType().GetProperty(name, All)?.GetValue(target) ?? target.GetType().GetField(name, All)?.GetValue(target);

        public static T Setting<T>(string name) =>
            typeof(Orbit.AppSettings).GetProperty(name)?.GetValue(Orbit.AppSettings.Current) is T value ? value : default;
    }

    /* A second start hands its folder to the window that is already open */
    internal static class Single
    {
        static string Name => "RvwFiles-" + System.Diagnostics.Process.GetCurrentProcess().SessionId + "-" + Environment.UserName;

        [DllImport("user32.dll")]
        static extern bool AllowSetForegroundWindow(int process);

        [DllImport("user32.dll")]
        static extern bool SetForegroundWindow(IntPtr window);

        public static bool Forward(string[] args)
        {
            if (!Mutex.TryOpenExisting(Name, out Mutex open))
                return false;
            open.Dispose();
            using var pipe = new NamedPipeClientStream(".", Name, PipeDirection.InOut);
            pipe.Connect(3000);
            AllowSetForegroundWindow(-1);
            using var writer = new BinaryWriter(pipe);
            writer.Write(args.Length);
            foreach (string arg in args)
                writer.Write(arg.Contains(':') || arg.StartsWith('-') || arg.StartsWith('\\') ? arg : Path.GetFullPath(arg));
            writer.Flush();
            return pipe.ReadByte() == 1;
        }

        static Mutex held;

        public static void Listen()
        {
            held = new Mutex(false, Name);
            new Thread(Serve) { IsBackground = true, Name = "RvwFiles" }.Start();
        }

        static void Serve()
        {
            while (true)
            {
                try
                {
                    using var pipe = new NamedPipeServerStream(Name, PipeDirection.InOut, 1, PipeTransmissionMode.Byte);
                    pipe.WaitForConnection();
                    using var reader = new BinaryReader(pipe);
                    int count = reader.ReadInt32();
                    if (count < 0 || count > 64)
                        continue;
                    string[] args = new string[count];
                    for (int i = 0; i < count; i++)
                        args[i] = reader.ReadString();
                    pipe.WriteByte(Deliver(args) ? (byte)1 : (byte)0);
                    pipe.Flush();
                }
                catch (Exception e) when (e is IOException or UnauthorizedAccessException or ObjectDisposedException)
                {
                    Thread.Sleep(200);
                }
            }
        }

        static bool Deliver(string[] args)
        {
            if (!args.Contains("--background"))
                Warm.Want();
            /* The window may still be starting */
            for (int i = 0; i < 600; i++)
            {
                Dispatcher dispatcher = Application.Current?.Dispatcher;
                if (dispatcher is { HasShutdownStarted: true })
                    return false;
                if (dispatcher != null && dispatcher.Invoke(() => Application.Current.MainWindow is { IsLoaded: true }))
                {
                    dispatcher.BeginInvoke(() => Open(args));
                    return true;
                }
                Thread.Sleep(100);
            }
            return false;
        }

        static string After(string[] args, string option)
        {
            int at = Array.IndexOf(args, option);

            return at >= 0 && at + 1 < args.Length && !args[at + 1].StartsWith("--") ? args[at + 1] : null;
        }

        static void Open(string[] args)
        {
            Window window = Application.Current.MainWindow;
            string path = args.FirstOrDefault(a => !a.StartsWith("--"))?.Trim('"');
            string mode = args.FirstOrDefault(a => a.StartsWith("--"));

            if (window == null || args.Contains("--background"))
                return;
            if (mode == "--edit")
            {
                Editor.Show(After(args, "--edit"), After(args, "--done"));
                return;
            }
            bool opened = Warm.Show(window);
            if (window.WindowState == WindowState.Minimized)
                SystemCommands.RestoreWindow(window);
            window.Activate();
            SetForegroundWindow(new WindowInteropHelper(window).Handle);
            if (mode == "--find")
                Reach.Call(window, "OpenFind");
            if (string.IsNullOrEmpty(path))
                return;
            path = SystemPlaces.Resolve(path);
            switch (mode)
            {
                case "--space": Reach.Call(window, "OpenSpace", path); return;
                case "--convert": Reach.Call(window, "OpenConvertPaths", new System.Collections.Generic.List<string> { path }); return;
                case "--lock": Reach.Call(window, "OpenLock", path, true); return;
                case "--unlock": Reach.Call(window, "OpenLock", path, false); return;
            }

            if (Select(window, args, opened))
                return;
            string select = null;
            if (File.Exists(path) && Orbit.Archives.IsArchiveFile(path))
                path = Orbit.Archives.Make(path, "");
            else if (File.Exists(path))
            {
                select = path;
                path = Path.GetDirectoryName(path);
            }
            ShowTab(window, path, opened, select);
        }

        /* Orbit does not know the folders of the system when it reads its command line */
        public static void Begin(Window window, string[] args)
        {
            string path = SystemPlaces.Resolve(args.FirstOrDefault(a => !a.StartsWith("--"))?.Trim('"'));

            if (SystemPlaces.Is(path) && Reach.Get(window, "startTab") is Orbit.TabState first)
                first.Path = path;
            if (args.Contains("--find"))
                window.Dispatcher.BeginInvoke(DispatcherPriority.ApplicationIdle, () => Reach.Call(window, "OpenFind"));
            Select(window, args, true);
        }

        /* folder --select item */
        static bool Select(Window window, string[] args, bool replace)
        {
            int at = Array.IndexOf(args, "--select");

            if (at < 1 || at + 1 >= args.Length)
                return false;
            string folder = SystemPlaces.Resolve(args[at - 1]);
            ShowTab(window, folder, replace, args[at + 1]);
            return true;
        }

        /* A window that was just opened has one tab that nobody chose */
        static void ShowTab(Window window, string path, bool replace, string select)
        {
            if (!replace || Reach.Setting<bool>("RestoreTabs"))
                FindTab(window, path);
            if (replace || select != null)
                Reach.Call(window, "Navigate", path, select, false, false);
        }

        static void FindTab(Window window, string path)
        {
            if (Reach.Get(window, "Tabs") is IEnumerable tabs)
            {
                foreach (object tab in tabs)
                {
                    if (string.Equals((string)Reach.Get(tab, "Path"), path.Length > 3 ? path.TrimEnd('\\') : path,
                                      StringComparison.OrdinalIgnoreCase))
                    {
                        Reach.Call(window, "SwitchTo", tab);
                        return;
                    }
                }
            }
            Reach.Call(window, "AddTab", path, true);
        }
    }
}
