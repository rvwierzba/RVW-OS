/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Keep Orbit ready, so that its window opens at once
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System;
using System.Collections;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Threading;
using Orbit;

namespace Rvw
{
    /* The system starts Orbit with --background at logon. The window is made out of sight and hidden, and closing it
       hides it again. weave.cs calls the hooks from Orbit */
    public static class Warm
    {
        /* A computer with 3 GB says a little less */
        const long EnoughMemory = 5L << 29;
        const double OutOfSight = -30000;
        static readonly ManualResetEventSlim wanted = new();
        static bool unseen, searching, startSearch, maximized;
        static double left, top;
        static DispatcherTimer search;

        public static bool Unseen => unseen;

        /* The live system has its disk in the memory */
        static bool IsAllowed =>
            GC.GetGCMemoryInfo().TotalAvailableMemoryBytes >= EnoughMemory &&
            !string.Equals(Environment.GetEnvironmentVariable("SystemDrive"), "X:", StringComparison.OrdinalIgnoreCase);

        public static void Start()
        {
            if (!IsAllowed)
                Environment.Exit(0);
            unseen = true;
            /* The programs that the user sees come first */
            SetPriority(ProcessPriorityClass.BelowNormal);
        }

        public static void Want()
        {
            if (wanted.IsSet)
                return;
            wanted.Set();
            SetPriority(ProcessPriorityClass.Normal);
        }

        static void SetPriority(ProcessPriorityClass priority)
        {
            try
            {
                using Process process = Process.GetCurrentProcess();
                process.PriorityClass = priority;
            }
            catch (Win32Exception)
            {
            }
        }

        public static void Loaded(Window window)
        {
            if (unseen)
                window.ContentRendered += (_, _) => window.Dispatcher.BeginInvoke(DispatcherPriority.ApplicationIdle, () => Hide(window));
        }

        static void Hide(Window window)
        {
            if (!unseen || wanted.IsSet)
                return;
            window.Hide();
            Rest(window);
        }

        static void Rest(Window window)
        {
            (Reach.Get(window, "driveTimer") as DispatcherTimer)?.Stop();
            SetPriority(ProcessPriorityClass.Normal);
            GC.Collect(2, GCCollectionMode.Aggressive, true, true);
        }

        [DllImport("dwmapi.dll")]
        static extern int DwmSetWindowAttribute(IntPtr window, int attribute, in int value, int size);

        static void Cloak(Window window, bool cloak)
        {
            const int DWMWA_CLOAK = 13;

            DwmSetWindowAttribute(new WindowInteropHelper(window).Handle, DWMWA_CLOAK, cloak ? 1 : 0, sizeof(int));
        }

        /* The window comes up when it has its folder, not with what it showed when it was closed */
        static void Uncover(Window window)
        {
            Stopwatch time = Stopwatch.StartNew();
            /* Runs when the window has nothing left to lay out; the next time, what it laid out was drawn too */
            DispatcherTimer timer = new(DispatcherPriority.ContextIdle) { Interval = TimeSpan.FromMilliseconds(15) };
            int ready = 0;

            timer.Tick += (_, _) =>
            {
                if ((Reach.Get(window, "loading") is true || ++ready < 3) && time.ElapsedMilliseconds < 400)
                    return;
                timer.Stop();
                Cloak(window, false);
            };
            timer.Start();
        }

        /* True when the window was not on the screen, and shows the folder of the user */
        public static bool Show(Window window)
        {
            if (window.IsVisible && !unseen)
                return false;
            if (unseen)
            {
                unseen = false;
                window.ShowActivated = true;
                window.ShowInTaskbar = true;
                window.Left = double.IsNaN(left) ? SystemParameters.WorkArea.Left + (SystemParameters.WorkArea.Width - window.Width) / 2 : left;
                window.Top = double.IsNaN(top) ? SystemParameters.WorkArea.Top + (SystemParameters.WorkArea.Height - window.Height) / 2 : top;
                Look.KeepOnScreen(window);
                if (maximized)
                    window.WindowState = WindowState.Maximized;
            }
            Cloak(window, true);
            /* What was drawn out of the screen is not there when the window comes into it */
            window.Hide();
            window.Show();
            Uncover(window);
            Reach.Call(window, "RefreshDrives");
            (Reach.Get(window, "driveTimer") as DispatcherTimer)?.Start();
            SearchLater();
            return true;
        }

        /* Hooks */

        public static void Place(Window window)
        {
            if (!unseen)
                return;
            maximized = window.WindowState == WindowState.Maximized;
            bool centered = window.WindowStartupLocation != WindowStartupLocation.Manual;
            left = centered ? double.NaN : window.Left;
            top = centered ? double.NaN : window.Top;
            window.WindowState = WindowState.Normal;
            window.WindowStartupLocation = WindowStartupLocation.Manual;
            window.Left = window.Top = OutOfSight;
            window.ShowInTaskbar = false;
            window.ShowActivated = false;
        }

        /* The place of a window that nobody saw is not worth saving */
        public static bool Capture(Window window) => unseen;

        public static void Closing(Window window, object _, CancelEventArgs e)
        {
            if (e.Cancel || !IsAllowed)
                return;
            e.Cancel = true;
            search?.Stop();
            searching = false;
            window.Dispatcher.BeginInvoke(() =>
            {
                window.Hide();
                Reach.Call(window, "ClosePreview");
                Reach.Call(window, "CloseFind");
                if (!Reach.Setting<bool>("RestoreTabs") && Reach.Get(window, "Tabs") is IList tabs && Reach.Get(window, "current") is TabState current)
                {
                    foreach (TabState tab in tabs.Cast<TabState>().Where(t => t != current).ToList())
                        tabs.Remove(tab);
                    current.Back.Clear();
                    current.Forward.Clear();
                    GoHome(window);
                }
                Rest(window);
            });
        }

        public static void GoHome(Window window) =>
            Reach.Call(window, "Navigate", Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), null, false, false);

        /* The entrance costs more than it shows */
        public static bool Still(out bool animate)
        {
            animate = false;
            return true;
        }

        /* Reading all the names of the disk waits until the window has been in use for a while, or until a search */
        public static bool Search()
        {
            if (startSearch)
                return false;
            if (!unseen)
                SearchLater();
            return true;
        }

        public static bool SearchNow(Window _)
        {
            if (!searching)
                StartSearch();
            return false;
        }

        static void SearchLater()
        {
            if (searching)
                return;
            search?.Stop();
            search = new DispatcherTimer(TimeSpan.FromSeconds(60), DispatcherPriority.Background, (_, _) => StartSearch(), Dispatcher.CurrentDispatcher);
        }

        static void StartSearch()
        {
            search?.Stop();
            searching = startSearch = true;
            SearchService.Start();
            startSearch = false;
        }
    }
}
