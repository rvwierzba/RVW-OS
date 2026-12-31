/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Show the texts of Orbit in Portuguese and Spanish
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;

namespace Rvw
{
    internal static class Language
    {
        static readonly Dictionary<string, string> exact = new();
        static readonly List<Pattern> patterns = new();
        static readonly ConcurrentDictionary<string, string> seen = new();

        public static void Install()
        {
            int column = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName switch { "pt" => 1, "es" => 2, _ => 0 };

            if (column == 0)
                return;
            Load(column);
            Hook(TextBlock.TextProperty, typeof(TextBlock));
            Hook(AccessText.TextProperty, typeof(AccessText));
            Hook(Run.TextProperty, typeof(Run));
            Hook(TextBox.TextProperty, typeof(TextBox));
            Hook(Window.TitleProperty, typeof(Window));
        }

        static void Load(int column)
        {
            using Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("texts.txt");
            using StreamReader reader = new(stream, Encoding.UTF8);

            while (reader.ReadLine() is string line)
            {
                if (line.Length == 0 || line[0] == ';')
                    continue;
                string[] parts = line.Replace(@"\|", "\0").Split('|');
                if (parts.Length != 3)
                    continue;
                string from = Plain(parts[0]).Replace('\0', '|'), to = Plain(parts[column]).Replace('\0', '|');
                if (!from.Contains("{0}"))
                {
                    exact[from] = to;
                    continue;
                }
                /* A short text such as "{0} of {1}" would also match names of files */
                patterns.Add(new Pattern(from, to, from.StartsWith("{0}") && !from.StartsWith("{0} —") && !from.Contains("Modified")));
            }
        }

        /* A text with {0}, {1} and {2}, always in that order, where the parts that change are. Making regular expressions of
           all of them takes longer than the rest of the start */
        sealed class Pattern
        {
            public readonly string To;
            readonly string[] fixedParts;
            readonly bool number;

            public Pattern(string from, string to, bool startsWithNumber)
            {
                To = to;
                fixedParts = from.Split(new[] { "{0}", "{1}", "{2}" }, StringSplitOptions.None);
                number = startsWithNumber;
            }

            public bool Match(string text, out string[] parts)
            {
                parts = null;
                if (!text.StartsWith(fixedParts[0], StringComparison.Ordinal) || !text.EndsWith(fixedParts[^1], StringComparison.Ordinal) ||
                    (number && !char.IsAsciiDigit(text[0])))
                    return false;
                string[] found = new string[fixedParts.Length - 1];
                int at = fixedParts[0].Length, last = text.Length - fixedParts[^1].Length;
                for (int i = 0; i < found.Length; i++)
                {
                    int end = last;
                    if (i < found.Length - 1)
                        end = at < last ? text.IndexOf(fixedParts[i + 1], at + 1, last - at - 1, StringComparison.Ordinal) : -1;
                    if (end <= at)
                        return false;
                    found[i] = text[at..end];
                    at = end + (i < found.Length - 1 ? fixedParts[i + 1].Length : 0);
                }
                parts = found;
                return true;
            }
        }

        static string Plain(string text) => text.Replace(@"\n", "\n").Replace(@"\\", @"\");

        public static string Translate(string text)
        {
            if (string.IsNullOrEmpty(text) || text.Length > 600 || exact.Count == 0)
                return text;
            if (exact.TryGetValue(text, out string known) || seen.TryGetValue(text, out known))
                return known;

            string result = LongDate(Dates(text));
            foreach (Pattern pattern in patterns)
            {
                if (!pattern.Match(text, out string[] parts))
                    continue;
                result = pattern.To;
                for (int i = 0; i < parts.Length; i++)
                    result = Fill(result, $"{{{i}}}", parts[i]);
                break;
            }
            /* Orbit adds to a line that is on the screen already, so some of its parts may be translated and others not */
            if (result == text && text.Contains("  ·  "))
                result = string.Join("  ·  ", Array.ConvertAll(text.Split("  ·  "), Translate));
            if (seen.Count > 4000)
                seen.Clear();
            return seen[text] = result;
        }

        static string LongDate(string text) =>
            DateTime.TryParseExact(text, "dddd, d MMMM yyyy  ·  h:mm tt", CultureInfo.CurrentCulture, DateTimeStyles.None, out DateTime date)
                ? date.ToString("f", CultureInfo.CurrentCulture) : text;

        /* What stands between quotation marks is the name of something */
        static string Fill(string text, string mark, string value) =>
            text.Replace(mark, text.Contains("“" + mark) ? value : Translate(value));

        /* The text is translated on its way to the screen, so Orbit itself still works with its own */
        static void Hook(DependencyProperty property, Type owner)
        {
            PropertyMetadata metadata = property.GetMetadata(owner);
            FieldInfo field = typeof(PropertyMetadata).GetField("_coerceValueCallback", BindingFlags.Instance | BindingFlags.NonPublic);
            CoerceValueCallback before = metadata.CoerceValueCallback;

            field?.SetValue(metadata, (CoerceValueCallback)((target, value) =>
            {
                if (value is string text)
                    value = IsName(target, text) ? Dates(text) : Translate(text);
                return before == null ? value : before(target, value);
            }));
        }

        /* The note about a file starts with its name and tells its dates in the last lines */
        static string Dates(string text)
        {
            if (!text.Contains("\nModified ") && !text.Contains("\nDeleted "))
                return text;
            string[] lines = text.Split('\n');
            for (int i = 1; i < lines.Length; i++)
            {
                if (lines[i].StartsWith("Modified ") || lines[i].StartsWith("From ") || lines[i].StartsWith("Deleted ") || lines[i] == "File folder")
                    lines[i] = Translate(lines[i]);
            }
            return string.Join("\n", lines);
        }

        /* Names of files and folders are never translated */
        static bool IsName(DependencyObject target, string text)
        {
            /* Only the boxes that Properties makes to let the user copy from them */
            if (target is TextBox box && (box.Name.Length != 0 || (box.Parent != null && !box.IsReadOnly)))
                return true;

            object data = target switch
            {
                FrameworkElement element => element.DataContext,
                FrameworkContentElement element => element.DataContext,
                _ => null
            };

            return data?.GetType().Name switch
            {
                "FileItem" or "SearchHit" => true,
                "TabState" or "Crumb" => Reach.Get(data, "Path") is string path && path != "recycle:" && text != "Home" && !text.EndsWith(')'),
                _ => false
            };
        }
    }

    /* Message boxes belong to the system, so their text is replaced as they open */
    internal static class Dialogs
    {
        delegate IntPtr HookProc(int code, IntPtr wParam, IntPtr lParam);
        delegate bool EnumProc(IntPtr window, IntPtr lParam);

        [StructLayout(LayoutKind.Sequential)]
        struct RECT { public int Left, Top, Right, Bottom; }

        [DllImport("user32.dll")] static extern IntPtr SetWindowsHookEx(int hook, HookProc proc, IntPtr module, uint thread);
        [DllImport("user32.dll")] static extern IntPtr CallNextHookEx(IntPtr hook, int code, IntPtr wParam, IntPtr lParam);
        [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
        [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr window, EnumProc proc, IntPtr lParam);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr window, StringBuilder name, int size);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr window, StringBuilder text, int size);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool SetWindowText(IntPtr window, string text);
        [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr window, out RECT rect);
        [DllImport("user32.dll")] static extern bool ScreenToClient(IntPtr window, ref RECT point);
        [DllImport("user32.dll")] static extern bool MoveWindow(IntPtr window, int x, int y, int width, int height, bool repaint);
        [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr window);
        [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr window, IntPtr dc);
        [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr item);
        [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr window, int message, IntPtr wParam, IntPtr lParam);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int DrawText(IntPtr dc, string text, int length, ref RECT rect, uint format);

        static readonly HookProc proc = OnHook;
        static IntPtr hook, done;

        public static void Install()
        {
            const int WH_CBT = 5;

            if (hook == IntPtr.Zero)
                hook = SetWindowsHookEx(WH_CBT, proc, IntPtr.Zero, GetCurrentThreadId());
        }

        static IntPtr OnHook(int code, IntPtr wParam, IntPtr lParam)
        {
            const int HCBT_ACTIVATE = 5;

            if (code == HCBT_ACTIVATE && wParam != done && Class(wParam) == "#32770")
            {
                done = wParam;
                Translate(wParam);
            }
            return CallNextHookEx(hook, code, wParam, lParam);
        }

        static string Class(IntPtr window)
        {
            StringBuilder name = new(64);
            GetClassName(window, name, name.Capacity);
            return name.ToString();
        }

        static string Text(IntPtr window)
        {
            StringBuilder text = new(1024);
            GetWindowText(window, text, text.Capacity);
            return text.ToString();
        }

        static void Translate(IntPtr dialog)
        {
            List<IntPtr> children = new();
            int grow = 0;

            SetWindowText(dialog, Language.Translate(Text(dialog)));
            EnumChildWindows(dialog, (child, _) => { children.Add(child); return true; }, IntPtr.Zero);
            foreach (IntPtr child in children)
            {
                string before = Text(child), after = Language.Translate(before);
                if (Class(child) != "Static" || before == after)
                    continue;
                GetWindowRect(child, out RECT rect);
                int width = rect.Right - rect.Left, height = rect.Bottom - rect.Top;
                RECT need = new() { Right = width };
                IntPtr dc = GetDC(child), old = SelectObject(dc, SendMessage(child, 0x31 /* WM_GETFONT */, IntPtr.Zero, IntPtr.Zero));
                DrawText(dc, after, -1, ref need, 0x2C10 /* CALCRECT, WORDBREAK, EDITCONTROL, NOPREFIX */);
                SelectObject(dc, old);
                ReleaseDC(child, dc);
                grow = Math.Max(0, need.Bottom - height);
                ScreenToClient(dialog, ref rect);
                MoveWindow(child, rect.Left, rect.Top, width, height + grow, false);
                SetWindowText(child, after);
            }
            if (grow == 0)
                return;
            foreach (IntPtr child in children)
            {
                if (Class(child) != "Button")
                    continue;
                GetWindowRect(child, out RECT rect);
                int width = rect.Right - rect.Left, height = rect.Bottom - rect.Top;
                ScreenToClient(dialog, ref rect);
                MoveWindow(child, rect.Left, rect.Top + grow, width, height, false);
            }
            GetWindowRect(dialog, out RECT all);
            MoveWindow(dialog, all.Left, all.Top, all.Right - all.Left, all.Bottom - all.Top + grow, true);
        }
    }
}
