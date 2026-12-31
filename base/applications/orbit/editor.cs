/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     A window that opens and saves one text file: Orbit.exe --edit file
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System;
using System.ComponentModel;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Threading;
using Microsoft.Win32;

namespace Rvw
{
    /* The styles of Orbit without its window */
    internal static class Editor
    {
        public static bool IsOpen { get; private set; }

        /* A button of its own in the Dock */
        const string ModelId = "RVW.Text";

        [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
        static extern int SetCurrentProcessExplicitAppUserModelID(string id);

        public static void Start(string path)
        {
            SetCurrentProcessExplicitAppUserModelID(ModelId);
            IsOpen = true;
            Thread thread = new(() => Run(path));
            thread.SetApartmentState(ApartmentState.STA);
            thread.Start();
            thread.Join();
        }

        [StructLayout(LayoutKind.Sequential, Pack = 4)]
        struct PROPERTYKEY { public Guid Format; public int Id; }

        [StructLayout(LayoutKind.Sequential)]
        struct PROPVARIANT { public short Type, Reserved1, Reserved2, Reserved3; public IntPtr Value, More; }

        [ComImport, Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IPropertyStore
        {
            void GetCount();
            void GetAt();
            void GetValue();
            [PreserveSig] int SetValue(in PROPERTYKEY key, in PROPVARIANT value);
        }

        [DllImport("shell32.dll")]
        static extern int SHGetPropertyStoreForWindow(IntPtr window, in Guid id, [MarshalAs(UnmanagedType.Interface)] out IPropertyStore store);

        /* In the process of the folders, which is ready already. The event is for the program that waits for the window */
        public static void Show(string path, string done)
        {
            EditorWindow window = new(path);

            window.SourceInitialized += (_, _) =>
            {
                const short VT_LPWSTR = 31;
                PROPERTYKEY key = new() { Format = new Guid("9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3"), Id = 5 };
                PROPVARIANT value = new() { Type = VT_LPWSTR, Value = Marshal.StringToCoTaskMemUni(ModelId) };

                if (SHGetPropertyStoreForWindow(new WindowInteropHelper(window).Handle, typeof(IPropertyStore).GUID, out IPropertyStore store) >= 0)
                    store.SetValue(key, value);
                Marshal.FreeCoTaskMem(value.Value);
            };
            window.Closed += (_, _) =>
            {
                if (done != null && EventWaitHandle.TryOpenExisting(done, out EventWaitHandle waiting))
                {
                    waiting.Set();
                    waiting.Dispose();
                }
            };
            window.Show();
            window.Activate();
        }

        static void Run(string path)
        {
            DispatcherHooks hooks = Dispatcher.CurrentDispatcher.Hooks;
            DispatcherOperation start = null;
            void Posted(object sender, DispatcherHookEventArgs e) => start ??= e.Operation;

            /* What the program does when it starts would open the window of the folders */
            hooks.OperationPosted += Posted;
            Orbit.App app = new();
            hooks.OperationPosted -= Posted;
            start?.Abort();

            app.InitializeComponent();
            app.DispatcherUnhandledException += (_, e) =>
            {
                e.Handled = true;
                (app.MainWindow as EditorWindow)?.Say(e.Exception.Message);
            };
            Look.Start();
            Orbit.Themes.Apply(Look.ThemeName, 0);
            app.Run(new EditorWindow(path));
        }
    }

    /* A text file: its characters, how they are written and how its lines end */
    internal sealed class TextFile
    {
        public Encoding Encoding = new UTF8Encoding(false);
        public string LineEnd = "\r\n";
        public string Text = "";

        public string EncodingName => Encoding switch
        {
            UTF8Encoding utf8 => utf8.GetPreamble().Length != 0 ? "UTF-8 BOM" : "UTF-8",
            UnicodeEncoding { CodePage: 1200 } => "UTF-16 LE",
            UnicodeEncoding => "UTF-16 BE",
            _ => "ANSI"
        };

        public string LineEndName => LineEnd switch { "\n" => "LF", "\r" => "CR", _ => "CRLF" };

        static Encoding Ansi()
        {
            Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
            int page = CultureInfo.CurrentCulture.TextInfo.ANSICodePage;
            return Encoding.GetEncoding(page > 0 ? page : 1252);
        }

        public static TextFile Read(string path)
        {
            TextFile file = new();
            byte[] data;

            using (FileStream stream = new(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            {
                data = new byte[stream.Length];
                stream.ReadExactly(data);
            }
            if (data.AsSpan().StartsWith(new byte[] { 0xEF, 0xBB, 0xBF }))
                file.Encoding = new UTF8Encoding(true);
            else if (data.AsSpan().StartsWith(new byte[] { 0xFF, 0xFE }))
                file.Encoding = new UnicodeEncoding(false, true);
            else if (data.AsSpan().StartsWith(new byte[] { 0xFE, 0xFF }))
                file.Encoding = new UnicodeEncoding(true, true);
            else
            {
                try
                {
                    new UTF8Encoding(false, true).GetCharCount(data);
                }
                catch (DecoderFallbackException)
                {
                    file.Encoding = Ansi();
                }
            }

            int skip = file.Encoding.GetPreamble().Length;
            file.Text = file.Encoding.GetString(data, skip, data.Length - skip);
            int crlf = 0, lf = 0, cr = 0;
            for (int i = 0; i < file.Text.Length; i++)
            {
                if (file.Text[i] == '\n')
                    lf++;
                else if (file.Text[i] == '\r')
                {
                    if (i + 1 < file.Text.Length && file.Text[i + 1] == '\n')
                    {
                        crlf++;
                        i++;
                    }
                    else
                        cr++;
                }
            }
            if (lf > crlf && lf >= cr)
                file.LineEnd = "\n";
            else if (cr > crlf && cr > lf)
                file.LineEnd = "\r";
            return file;
        }

        /* Characters that the old encoding cannot hold would be lost, so the file becomes UTF-8 */
        public void Write(string path, string text)
        {
            text = text.Replace("\r\n", "\n").Replace('\r', '\n');
            if (LineEnd != "\n")
                text = text.Replace("\n", LineEnd);
            if (Encoding is not (UTF8Encoding or UnicodeEncoding) && Encoding.GetString(Encoding.GetBytes(text)) != text)
                Encoding = new UTF8Encoding(false);

            byte[] data = Encoding.GetPreamble().Concat(Encoding.GetBytes(text)).ToArray();
            /* Written over the same file, which keeps its owner, attributes and streams */
            using FileStream stream = new(path, FileMode.OpenOrCreate, FileAccess.Write, FileShare.Read);
            stream.Write(data);
            stream.SetLength(data.Length);
            stream.Flush(true);
            Text = text;
        }
    }

    internal sealed class EditorWindow : Window
    {
        const string Markup = """
            <Border xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
                    xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
                    x:Name="Frame" BorderThickness="1" BorderBrush="{DynamicResource LineBrush}" Background="{DynamicResource ContentBg}">
              <Grid>
                <Grid.RowDefinitions>
                  <RowDefinition Height="40"/><RowDefinition Height="Auto"/><RowDefinition Height="*"/><RowDefinition Height="28"/>
                </Grid.RowDefinitions>
                <Border Background="{DynamicResource SidebarBg}">
                  <DockPanel>
                    <StackPanel DockPanel.Dock="Right" Orientation="Horizontal">
                      <Button x:Name="New" Style="{DynamicResource IconButton}" Content="&#xE710;"/>
                      <Button x:Name="OpenFile" Style="{DynamicResource IconButton}" Content="&#xE8E5;"/>
                      <Button x:Name="Save" Style="{DynamicResource IconButton}" Content="&#xE74E;"/>
                      <Button x:Name="Find" Style="{DynamicResource IconButton}" Content="&#xE721;"/>
                      <ToggleButton x:Name="Wrap" Style="{DynamicResource IconToggle}" Content="&#xE751;"/>
                      <Button x:Name="Print" Style="{DynamicResource IconButton}" Content="&#xE749;" Margin="0,0,12,0"/>
                      <Button x:Name="Min" Style="{DynamicResource WinButton}" Content="&#xE921;"/>
                      <Button x:Name="MaxBtn" Style="{DynamicResource WinButton}" Content="&#xE922;"/>
                      <Button x:Name="Quit" Style="{DynamicResource WinCloseButton}" Content="&#xE8BB;"/>
                    </StackPanel>
                    <Image x:Name="Picture" Width="20" Height="20" Margin="12,0,10,0"/>
                    <TextBlock x:Name="Caption" VerticalAlignment="Center" FontSize="13.5" TextTrimming="CharacterEllipsis" Margin="0,0,16,0"/>
                  </DockPanel>
                </Border>
                <Border x:Name="Bar" Grid.Row="1" Visibility="Collapsed" Background="{DynamicResource PanelBg}" Padding="10,8">
                  <DockPanel>
                    <Button x:Name="BarClose" DockPanel.Dock="Right" Style="{DynamicResource IconButton}" Content="&#xE711;" FontSize="12"/>
                    <Button x:Name="ReplaceAll" DockPanel.Dock="Right" Style="{DynamicResource CmdButton}"/>
                    <Button x:Name="ReplaceOne" DockPanel.Dock="Right" Style="{DynamicResource CmdButton}"/>
                    <ToggleButton x:Name="Case" DockPanel.Dock="Right" Style="{DynamicResource IconToggle}" Content="Aa" FontFamily="Segoe UI"
                                  FontSize="13" Margin="4,0"/>
                    <Button x:Name="Next" DockPanel.Dock="Right" Style="{DynamicResource IconButton}" Content="&#xE70D;" FontSize="12"/>
                    <Button x:Name="Previous" DockPanel.Dock="Right" Style="{DynamicResource IconButton}" Content="&#xE70E;" FontSize="12"/>
                    <UniformGrid Rows="1">
                      <TextBox x:Name="What" Style="{DynamicResource FieldBox}" Height="32" Margin="0,0,8,0"/>
                      <TextBox x:Name="With" Style="{DynamicResource FieldBox}" Height="32" Margin="0,0,8,0"/>
                    </UniformGrid>
                  </DockPanel>
                </Border>
                <TextBox x:Name="Body" Grid.Row="2" AcceptsReturn="True" AcceptsTab="True" UndoLimit="1000" BorderThickness="0"
                         Background="Transparent" Foreground="{DynamicResource TextBrush}" CaretBrush="{DynamicResource TextBrush}"
                         SelectionBrush="{DynamicResource AccentBrush}" SelectionOpacity="0.35" IsInactiveSelectionHighlightEnabled="True"
                         Padding="14,10,6,10" FontFamily="Cascadia Mono, Consolas, Courier New, Noto Sans, Noto Emoji, Segoe UI Emoji" FocusVisualStyle="{x:Null}"
                         VerticalScrollBarVisibility="Auto" HorizontalScrollBarVisibility="Auto" AllowDrop="True">
                  <TextBox.Template>
                    <ControlTemplate TargetType="TextBox">
                      <ScrollViewer x:Name="PART_ContentHost" Padding="{TemplateBinding Padding}" Background="{TemplateBinding Background}"
                                    Focusable="False"/>
                    </ControlTemplate>
                  </TextBox.Template>
                </TextBox>
                <Border Grid.Row="3" Background="{DynamicResource SidebarBg}">
                  <DockPanel Margin="14,0" TextElement.Foreground="{DynamicResource MutedBrush}" TextElement.FontSize="12">
                    <TextBlock x:Name="Written" DockPanel.Dock="Right" VerticalAlignment="Center"/>
                    <TextBlock x:Name="Zoom" DockPanel.Dock="Right" VerticalAlignment="Center" Margin="0,0,20,0"/>
                    <TextBlock x:Name="Place" VerticalAlignment="Center"/>
                  </DockPanel>
                </Border>
                <Grid x:Name="Veil" Grid.RowSpan="4" Background="#80000000" Visibility="Collapsed">
                  <Border Background="{DynamicResource MenuBg}" BorderBrush="{DynamicResource LineBrush}" BorderThickness="1" CornerRadius="10"
                          Padding="24,20" MinWidth="320" MaxWidth="480" HorizontalAlignment="Center" VerticalAlignment="Center">
                    <StackPanel>
                      <TextBlock x:Name="Question" TextWrapping="Wrap" FontSize="14.5"/>
                      <StackPanel x:Name="Answers" Orientation="Horizontal" HorizontalAlignment="Right" Margin="0,20,0,0"/>
                    </StackPanel>
                  </Border>
                </Grid>
              </Grid>
            </Border>
            """;

        const string Key = @"HKEY_CURRENT_USER\Software\RVW OS\Editor";
        const double Normal = 14;

        static readonly int language = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName switch { "pt" => 1, "es" => 2, _ => 0 };

        static string T(string en, string pt, string es) => language switch { 1 => pt, 2 => es, _ => en };

        readonly FrameworkElement root;
        readonly TextBox body, what, with;
        TextFile file = new();
        string path;
        string saved = "";
        DateTime stamp;
        int zoom = 100;
        bool closing;

        public EditorWindow(string start)
        {
            root = (FrameworkElement)XamlReader.Parse(Markup);
            body = Part<TextBox>("Body");
            what = Part<TextBox>("What");
            with = Part<TextBox>("With");
            Content = root;
            WindowStyle = WindowStyle.None;
            UseLayoutRounding = SnapsToDevicePixels = true;
            Width = Math.Max(520, Setting("Width", 980));
            Height = Math.Max(320, Setting("Height", 660));
            MinWidth = 520;
            MinHeight = 260;
            WindowStartupLocation = WindowStartupLocation.CenterScreen;
            SetResourceReference(BackgroundProperty, "ContentBg");
            SetResourceReference(ForegroundProperty, "TextBrush");
            SetResourceReference(FontFamilyProperty, "UiFont");
            System.Windows.Shell.WindowChrome.SetWindowChrome(this, new System.Windows.Shell.WindowChrome
            {
                CaptionHeight = 40, ResizeBorderThickness = new Thickness(6), GlassFrameThickness = new Thickness(0),
                CornerRadius = new CornerRadius(0), UseAeroCaptionButtons = false
            });
            Icon = Look.Picture("note.ico", 256);
            Part<Image>("Picture").Source = Look.Picture("note.ico", 20);

            Command("New", T("New (Ctrl+N)", "Novo (Ctrl+N)", "Nuevo (Ctrl+N)"), () => Another(null));
            Command("OpenFile", T("Open (Ctrl+O)", "Abrir (Ctrl+O)", "Abrir (Ctrl+O)"), Open);
            Command("Save", T("Save (Ctrl+S)", "Salvar (Ctrl+S)", "Guardar (Ctrl+S)"), () => Save(false));
            Command("Find", T("Find and replace (Ctrl+F)", "Localizar e substituir (Ctrl+F)", "Buscar y reemplazar (Ctrl+F)"), ShowBar);
            Command("Wrap", T("Fit the lines to the window (Alt+Z)", "Ajustar as linhas à janela (Alt+Z)", "Ajustar las líneas a la ventana (Alt+Z)"), SetWrap);
            Command("Print", T("Print (Ctrl+P)", "Imprimir (Ctrl+P)", "Imprimir (Ctrl+P)"), Print);
            Command("Min", null, () => WindowState = WindowState.Minimized);
            Command("MaxBtn", null, () => WindowState = WindowState == WindowState.Maximized ? WindowState.Normal : WindowState.Maximized);
            Command("Quit", null, Close);
            Command("BarClose", null, HideBar);
            Command("Next", T("Next (Enter)", "Próximo (Enter)", "Siguiente (Intro)"), () => Search(true));
            Command("Previous", T("Previous (Shift+Enter)", "Anterior (Shift+Enter)", "Anterior (Mayús+Intro)"), () => Search(false));
            Command("Case", T("Match capital letters", "Diferenciar maiúsculas", "Distinguir mayúsculas"), () => { });
            Command("ReplaceOne", null, ReplaceOne);
            Command("ReplaceAll", null, ReplaceAll);
            Part<Button>("ReplaceOne").Content = T("Replace", "Substituir", "Reemplazar");
            Part<Button>("ReplaceAll").Content = T("All", "Tudo", "Todo");
            what.ToolTip = T("Find", "Localizar", "Buscar");
            with.ToolTip = T("Replace with", "Substituir por", "Reemplazar por");

            Part<ToggleButton>("Wrap").IsChecked = Setting("Wrap", 1) != 0;
            SetWrap();
            SetZoom(Setting("Zoom", 100));
            Load(start);

            body.TextChanged += (_, _) => ShowName();
            body.SelectionChanged += (_, _) => ShowPlace();
            body.PreviewDragOver += OnDragOver;
            body.PreviewDrop += OnDrop;
            PreviewMouseWheel += OnWheel;
            PreviewKeyDown += OnKey;
            Activated += (_, _) => CheckFile();
            StateChanged += (_, _) => ShowState();
            Loaded += (_, _) => { Look.Follow(this); ShowState(); body.Focus(); };
            Closing += OnClosing;
        }

        T Part<T>(string name) where T : class => (T)root.FindName(name);

        static int Setting(string name, int value) => Registry.GetValue(Key, name, value) is int saved ? saved : value;

        void Command(string name, string tip, Action action)
        {
            ButtonBase button = Part<ButtonBase>(name);

            button.Click += (_, _) => action();
            button.ToolTip = tip;
            System.Windows.Shell.WindowChrome.SetIsHitTestVisibleInChrome(button, true);
        }

        bool Changed => body.Text != saved;

        string FileName => path == null ? T("Untitled", "Sem título", "Sin título") : Path.GetFileName(path);

        void Load(string start)
        {
            path = string.IsNullOrWhiteSpace(start) ? null : Path.GetFullPath(start);
            file = new TextFile();
            if (path != null && !File.Exists(path) && !Path.HasExtension(path) && File.Exists(path + ".txt"))
                path += ".txt";
            if (path != null && File.Exists(path))
            {
                try
                {
                    file = TextFile.Read(path);
                    stamp = File.GetLastWriteTimeUtc(path);
                }
                catch (Exception e) when (e is IOException or UnauthorizedAccessException or OutOfMemoryException)
                {
                    path = null;
                    Dispatcher.BeginInvoke(() => Say(e.Message));
                }
            }
            body.IsUndoEnabled = false;
            body.Text = file.Text;
            body.IsUndoEnabled = true;
            saved = body.Text;
            body.CaretIndex = 0;
            ShowName();
            ShowPlace();
        }

        void ShowName()
        {
            bool changed = Changed;

            Part<TextBlock>("Caption").Text = (changed ? "• " : "") + FileName;
            Title = (changed ? "• " : "") + FileName;
        }

        void ShowPlace()
        {
            int line = body.Text.AsSpan(0, Math.Min(body.CaretIndex, body.Text.Length)).Count('\n');
            int start = body.CaretIndex > 0 ? body.Text.LastIndexOf('\n', body.CaretIndex - 1) + 1 : 0;

            Part<TextBlock>("Place").Text = string.Format(T("Line {0}, column {1}", "Linha {0}, coluna {1}", "Línea {0}, columna {1}"),
                                                          line + 1, body.CaretIndex - start + 1) +
                (body.SelectionLength > 0 ? "    " + string.Format(T("{0} selected", "{0} selecionados", "{0} seleccionados"), body.SelectionLength) : "");
            Part<TextBlock>("Written").Text = file.LineEndName + "    " + file.EncodingName;
            Part<TextBlock>("Zoom").Text = zoom + "%";
        }

        void ShowState()
        {
            bool full = WindowState == WindowState.Maximized;

            Part<Button>("MaxBtn").Content = full ? "\uE923" : "\uE922";
            Part<Border>("Frame").BorderThickness = new Thickness(full ? 0 : 1);
            Look.Round(this);
        }

        void SetWrap()
        {
            bool wrap = Part<ToggleButton>("Wrap").IsChecked == true;

            body.TextWrapping = wrap ? TextWrapping.Wrap : TextWrapping.NoWrap;
            body.HorizontalScrollBarVisibility = wrap ? ScrollBarVisibility.Disabled : ScrollBarVisibility.Auto;
        }

        void SetZoom(int value)
        {
            zoom = Math.Clamp(value, 50, 400);
            body.FontSize = Normal * zoom / 100;
            ShowPlace();
        }

        /* Each file has a window of its own */
        static void Another(string file)
        {
            if (!Editor.IsOpen)
            {
                Editor.Show(file, null);
                return;
            }
            System.Diagnostics.ProcessStartInfo start = new(Environment.ProcessPath) { UseShellExecute = false };

            start.ArgumentList.Add("--edit");
            if (file != null)
                start.ArgumentList.Add(file);
            System.Diagnostics.Process.Start(start)?.Dispose();
        }

        static string Filter => T("Text", "Texto", "Texto") + " (*.txt)|*.txt|" + T("All files", "Todos os arquivos", "Todos los archivos") + "|*.*";

        void Open()
        {
            OpenFileDialog dialog = new() { Filter = Filter, FilterIndex = 2 };

            if (dialog.ShowDialog(this) != true)
                return;
            if (path == null && !Changed && body.Text.Length == 0)
                Load(dialog.FileName);
            else
                Another(dialog.FileName);
        }

        bool Save(bool ask)
        {
            string target = path;

            if (ask || target == null)
            {
                SaveFileDialog dialog = new() { Filter = Filter, DefaultExt = ".txt", FileName = path == null ? "" : Path.GetFileName(path) };

                if (path != null)
                    dialog.InitialDirectory = Path.GetDirectoryName(path);
                if (dialog.ShowDialog(this) != true)
                    return false;
                target = dialog.FileName;
            }
            try
            {
                file.Write(target, body.Text);
                stamp = File.GetLastWriteTimeUtc(target);
            }
            catch (UnauthorizedAccessException)
            {
                Ask(string.Format(T("“{0}” cannot be changed in this place.", "“{0}” não pode ser alterado nesse lugar.", "“{0}” no se puede modificar en este lugar."), Path.GetFileName(target)),
                    (T("Save elsewhere", "Salvar em outro lugar", "Guardar en otro lugar"), () => Save(true)), (T("Cancel", "Cancelar", "Cancelar"), null));
                return false;
            }
            catch (IOException e)
            {
                Say(e.Message);
                return false;
            }
            path = target;
            saved = body.Text;
            ShowName();
            ShowPlace();
            return true;
        }

        /* Another program may have written the file in the meantime */
        void CheckFile()
        {
            if (path == null || !File.Exists(path) || Part<Grid>("Veil").IsVisible)
                return;
            DateTime now = File.GetLastWriteTimeUtc(path);
            if (now == stamp)
                return;
            stamp = now;
            void Again()
            {
                int caret = body.CaretIndex;
                double offset = body.VerticalOffset;

                Load(path);
                body.CaretIndex = Math.Min(caret, body.Text.Length);
                body.ScrollToVerticalOffset(offset);
            }
            if (!Changed)
                Again();
            else
                Ask(T("Another program changed this file. Load it again and lose what you wrote here?",
                      "Outro programa alterou este arquivo. Carregar de novo e perder o que você escreveu aqui?",
                      "Otro programa modificó este archivo. ¿Cargarlo de nuevo y perder lo que escribió aquí?"),
                    (T("Load again", "Carregar de novo", "Cargar de nuevo"), Again), (T("Keep mine", "Manter o meu", "Conservar lo mío"), null));
        }

        public void Say(string text) => Ask(text, ("OK", null));

        void Ask(string text, params (string Text, Action Action)[] answers)
        {
            Grid veil = Part<Grid>("Veil");
            StackPanel buttons = Part<StackPanel>("Answers");

            Part<TextBlock>("Question").Text = text;
            buttons.Children.Clear();
            foreach ((string label, Action action) in answers)
            {
                Button button = new() { Content = label, Margin = new Thickness(8, 0, 0, 0), Focusable = true };

                button.SetResourceReference(StyleProperty, "CmdButton");
                button.SetResourceReference(BackgroundProperty, buttons.Children.Count == 0 ? "SelectedBg" : "HoverBg");
                button.IsDefault = buttons.Children.Count == 0;
                button.IsCancel = buttons.Children.Count == answers.Length - 1;
                button.Click += (_, _) =>
                {
                    veil.Visibility = Visibility.Collapsed;
                    body.IsEnabled = true;
                    body.Focus();
                    action?.Invoke();
                };
                buttons.Children.Add(button);
            }
            body.IsEnabled = false;
            veil.Visibility = Visibility.Visible;
            Dispatcher.BeginInvoke(DispatcherPriority.Input, () => buttons.Children.Cast<Button>().FirstOrDefault()?.Focus());
        }

        void OnClosing(object sender, CancelEventArgs e)
        {
            if (!closing && Changed)
            {
                e.Cancel = true;
                Ask(string.Format(T("Save the changes to “{0}”?", "Salvar as alterações em “{0}”?", "¿Guardar los cambios en “{0}”?"), FileName),
                    (T("Save", "Salvar", "Guardar"), () => { if (Save(false)) Leave(); }),
                    (T("Don't save", "Não salvar", "No guardar"), Leave), (T("Cancel", "Cancelar", "Cancelar"), null));
                return;
            }
            if (WindowState == WindowState.Normal)
            {
                Registry.SetValue(Key, "Width", (int)ActualWidth);
                Registry.SetValue(Key, "Height", (int)ActualHeight);
            }
            Registry.SetValue(Key, "Zoom", zoom);
            Registry.SetValue(Key, "Wrap", Part<ToggleButton>("Wrap").IsChecked == true ? 1 : 0);
        }

        void Leave()
        {
            closing = true;
            Dispatcher.BeginInvoke(Close);
        }

        void ShowBar()
        {
            Part<Border>("Bar").Visibility = Visibility.Visible;
            if (body.SelectionLength > 0 && !body.SelectedText.Contains('\n'))
                what.Text = body.SelectedText;
            what.Focus();
            what.SelectAll();
        }

        void HideBar()
        {
            Part<Border>("Bar").Visibility = Visibility.Collapsed;
            body.Focus();
        }

        StringComparison Rule => Part<ToggleButton>("Case").IsChecked == true ? StringComparison.CurrentCulture : StringComparison.CurrentCultureIgnoreCase;

        void Search(bool forward)
        {
            string text = body.Text;
            int found;

            if (what.Text.Length == 0)
            {
                ShowBar();
                return;
            }
            if (forward)
            {
                found = text.IndexOf(what.Text, body.SelectionStart + body.SelectionLength, Rule);
                if (found < 0)
                    found = text.IndexOf(what.Text, Rule);
            }
            else
            {
                found = body.SelectionStart > 0 ? text.LastIndexOf(what.Text, body.SelectionStart - 1, Rule) : -1;
                if (found < 0 && text.Length > 0)
                    found = text.LastIndexOf(what.Text, Rule);
            }
            if (found < 0)
            {
                Part<TextBlock>("Place").Text = string.Format(T("“{0}” was not found", "“{0}” não foi encontrado", "No se encontró “{0}”"), what.Text);
                return;
            }
            body.Select(found, what.Text.Length);
            int line = body.GetLineIndexFromCharacterIndex(found);
            if (line >= 0)
                body.ScrollToLine(line);
        }

        void ReplaceOne()
        {
            if (what.Text.Length == 0)
                return;
            if (string.Equals(body.SelectedText, what.Text, Rule))
            {
                int start = body.SelectionStart;

                body.SelectedText = with.Text;
                body.Select(start + with.Text.Length, 0);
            }
            Search(true);
        }

        void ReplaceAll()
        {
            if (what.Text.Length == 0)
                return;
            string text = body.Text, result = text.Replace(what.Text, with.Text, Rule);

            if (result == text)
            {
                Search(true);
                return;
            }
            /* As one step that Ctrl+Z takes back */
            body.SelectAll();
            body.SelectedText = result;
            body.Select(0, 0);
        }

        void Print()
        {
            PrintDialog dialog = new();

            if (dialog.ShowDialog() != true)
                return;
            FlowDocument document = new(new Paragraph(new Run(body.Text)))
            {
                FontFamily = body.FontFamily, FontSize = 12, PagePadding = new Thickness(56), ColumnWidth = double.PositiveInfinity,
                PageWidth = dialog.PrintableAreaWidth, PageHeight = dialog.PrintableAreaHeight
            };
            dialog.PrintDocument(((IDocumentPaginatorSource)document).DocumentPaginator, FileName);
        }

        void OnWheel(object sender, MouseWheelEventArgs e)
        {
            if (Keyboard.Modifiers != ModifierKeys.Control)
                return;
            SetZoom(zoom + (e.Delta > 0 ? 10 : -10));
            e.Handled = true;
        }

        void OnKey(object sender, KeyEventArgs e)
        {
            Key key = e.Key == System.Windows.Input.Key.System ? e.SystemKey : e.Key;

            if (Part<Grid>("Veil").IsVisible)
                return;
            e.Handled = true;
            switch (Keyboard.Modifiers, key)
            {
                case (ModifierKeys.Control, System.Windows.Input.Key.N): Another(null); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.O): Open(); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.S): Save(false); return;
                case (ModifierKeys.Control | ModifierKeys.Shift, System.Windows.Input.Key.S): Save(true); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.P): Print(); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.W): Close(); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.F or System.Windows.Input.Key.H): ShowBar(); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.OemPlus or System.Windows.Input.Key.Add): SetZoom(zoom + 10); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.OemMinus or System.Windows.Input.Key.Subtract): SetZoom(zoom - 10); return;
                case (ModifierKeys.Control, System.Windows.Input.Key.D0 or System.Windows.Input.Key.NumPad0): SetZoom(100); return;
                case (ModifierKeys.None, System.Windows.Input.Key.F3): Search(true); return;
                case (ModifierKeys.Shift, System.Windows.Input.Key.F3): Search(false); return;
                case (ModifierKeys.None, System.Windows.Input.Key.F5):
                    body.SelectedText = DateTime.Now.ToString("g", CultureInfo.CurrentCulture);
                    body.Select(body.SelectionStart + body.SelectionLength, 0);
                    return;
                case (ModifierKeys.Alt, System.Windows.Input.Key.Z):
                    Part<ToggleButton>("Wrap").IsChecked = Part<ToggleButton>("Wrap").IsChecked != true;
                    SetWrap();
                    return;
                case (ModifierKeys.None, System.Windows.Input.Key.Escape) when Part<Border>("Bar").IsVisible: HideBar(); return;
                case (ModifierKeys.None or ModifierKeys.Shift, System.Windows.Input.Key.Enter) when what.IsKeyboardFocused:
                    Search(Keyboard.Modifiers == ModifierKeys.None);
                    return;
            }
            e.Handled = false;
        }

        static void OnDragOver(object sender, DragEventArgs e)
        {
            if (!e.Data.GetDataPresent(DataFormats.FileDrop))
                return;
            e.Effects = DragDropEffects.Copy;
            e.Handled = true;
        }

        void OnDrop(object sender, DragEventArgs e)
        {
            if (e.Data.GetData(DataFormats.FileDrop) is not string[] files)
                return;
            e.Handled = true;
            foreach (string item in files.Where(File.Exists).Take(8))
            {
                if (path == null && !Changed && body.Text.Length == 0)
                    Load(item);
                else
                    Another(item);
            }
        }
    }
}
