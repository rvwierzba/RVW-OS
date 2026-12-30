/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The round amber, green and red window buttons of the system
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System.Windows;
using System.Windows.Controls;
using System.Windows.Markup;
using System.Windows.Media;

namespace Rvw
{
    internal static class Buttons
    {
        /* Colors and sizes match media/themes/KDE/sources/rvw/rvwtheme.py, glyphs come from Fluent UI System Icons */
        const string Markup = """
            <ResourceDictionary xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
                                xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml">
              <Style x:Key="WinButton" TargetType="Button">
                <Setter Property="Width" Value="28"/>
                <Setter Property="Height" Value="40"/>
                <Setter Property="Focusable" Value="False"/>
                <Setter Property="Template">
                  <Setter.Value>
                    <ControlTemplate TargetType="Button">
                      <Grid Background="Transparent">
                        <Ellipse x:Name="Idle" Width="20" Height="20" Fill="@idle" Opacity="0"/>
                        <Ellipse x:Name="Disc" Width="20" Height="20" Fill="#F2605A"/>
                        <Path x:Name="Glyph" Width="12" Height="12" Fill="#D9141416" HorizontalAlignment="Center" VerticalAlignment="Center"
                              Data="@close"/>
                      </Grid>
                      <ControlTemplate.Triggers>
                        <Trigger Property="Content" Value="&#xE921;">
                          <Setter TargetName="Disc" Property="Fill" Value="#F0B43C"/>
                          <Setter TargetName="Glyph" Property="Data" Value="@minimize"/>
                        </Trigger>
                        <Trigger Property="Content" Value="&#xE922;">
                          <Setter TargetName="Disc" Property="Fill" Value="#3DBF55"/>
                          <Setter TargetName="Glyph" Property="Data" Value="@maximize"/>
                        </Trigger>
                        <Trigger Property="Content" Value="&#xE923;">
                          <Setter TargetName="Disc" Property="Fill" Value="#3DBF55"/>
                          <Setter TargetName="Glyph" Property="Data" Value="@restore"/>
                          <Setter TargetName="Glyph" Property="Width" Value="16"/>
                          <Setter TargetName="Glyph" Property="Height" Value="16"/>
                        </Trigger>
                        <MultiDataTrigger>
                          <MultiDataTrigger.Conditions>
                            <Condition Binding="{Binding IsActive, RelativeSource={RelativeSource AncestorType=Window}}" Value="False"/>
                            <Condition Binding="{Binding IsMouseOver, RelativeSource={RelativeSource Self}}" Value="False"/>
                          </MultiDataTrigger.Conditions>
                          <Setter TargetName="Disc" Property="Opacity" Value="0"/>
                          <Setter TargetName="Idle" Property="Opacity" Value="1"/>
                          <Setter TargetName="Glyph" Property="Fill" Value="@ink"/>
                        </MultiDataTrigger>
                        <MultiTrigger>
                          <MultiTrigger.Conditions>
                            <Condition Property="IsMouseOver" Value="True"/>
                            <Condition Property="Content" Value="&#xE921;"/>
                          </MultiTrigger.Conditions>
                          <Setter TargetName="Disc" Property="Fill" Value="#FFC95E"/>
                        </MultiTrigger>
                        <MultiTrigger>
                          <MultiTrigger.Conditions>
                            <Condition Property="IsMouseOver" Value="True"/>
                            <Condition Property="Content" Value="&#xE922;"/>
                          </MultiTrigger.Conditions>
                          <Setter TargetName="Disc" Property="Fill" Value="#5FD975"/>
                        </MultiTrigger>
                        <MultiTrigger>
                          <MultiTrigger.Conditions>
                            <Condition Property="IsMouseOver" Value="True"/>
                            <Condition Property="Content" Value="&#xE923;"/>
                          </MultiTrigger.Conditions>
                          <Setter TargetName="Disc" Property="Fill" Value="#5FD975"/>
                        </MultiTrigger>
                        <MultiTrigger>
                          <MultiTrigger.Conditions>
                            <Condition Property="IsMouseOver" Value="True"/>
                            <Condition Property="Content" Value="&#xE8BB;"/>
                          </MultiTrigger.Conditions>
                          <Setter TargetName="Disc" Property="Fill" Value="#FF7D77"/>
                        </MultiTrigger>
                        <Trigger Property="IsPressed" Value="True">
                          <Setter TargetName="Disc" Property="Opacity" Value="0.8"/>
                        </Trigger>
                      </ControlTemplate.Triggers>
                    </ControlTemplate>
                  </Setter.Value>
                </Setter>
              </Style>
              <Style x:Key="WinCloseButton" TargetType="Button" BasedOn="{StaticResource WinButton}">
                <Setter Property="Margin" Value="0,0,10,0"/>
              </Style>
            </ResourceDictionary>
            """;

        const string Close = "F1 m2.09 2.22.06-.07a.5.5 0 0 1 .63-.06l.07.06L6 5.29l3.15-3.14a.5.5 0 1 1 .7.7L6.71 6l3.14 3.15c.18.17.2.44.06.63l-.06.07a.5.5 0 0 1-.63.06l-.07-.06L6 6.71 2.85 9.85a.5.5 0 0 1-.7-.7L5.29 6 2.15 2.85a.5.5 0 0 1-.06-.63l.06-.07z";
        const string Minimize = "F1 M2 6c0-.28.22-.5.5-.5h7a.5.5 0 0 1 0 1h-7A.5.5 0 0 1 2 6";
        const string Maximize = "F1 M2 4c0-1.1.9-2 2-2h4a2 2 0 0 1 2 2v4a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2zm2-1a1 1 0 0 0-1 1v4a1 1 0 0 0 1 1h4a1 1 0 0 0 1-1V4a1 1 0 0 0-1-1z";
        const string Restore = "F1 M5.08 4c.21-.58.77-1 1.42-1H10a3 3 0 0 1 3 3v3.5c0 .65-.42 1.2-1 1.41V6a2 2 0 0 0-2-2zM4.5 5h5c.83 0 1.5.67 1.5 1.5v5c0 .83-.67 1.5-1.5 1.5h-5A1.5 1.5 0 0 1 3 11.5v-5C3 5.67 3.67 5 4.5 5m0 1a.5.5 0 0 0-.5.5v5c0 .28.22.5.5.5h5a.5.5 0 0 0 .5-.5v-5a.5.5 0 0 0-.5-.5z";

        /* Runs when a theme is applied: first before any window exists, later to follow a change of theme */
        public static void Install()
        {
            bool light = Orbit.Themes.Current.IsLight;
            string text = Markup.Replace("@idle", light ? "#1F000000" : "#738A9099").Replace("@ink", light ? "#80000000" : "#BFFFFFFF")
                                .Replace("@close", Close).Replace("@minimize", Minimize)
                                .Replace("@maximize", Maximize).Replace("@restore", Restore);
            ResourceDictionary styles = (ResourceDictionary)XamlReader.Parse(text);

            foreach (string name in new[] { "WinButton", "WinCloseButton" })
                Application.Current.Resources[name] = styles[name];
            foreach (Window window in Application.Current.Windows)
                Refresh(window);
        }

        public static void Refresh(Window window)
        {
            Refresh(window, window.GetType().Name != "MainWindow");
        }

        /* The other windows close with a plain cross, which in the main window belongs to the tabs */
        static void Refresh(DependencyObject parent, bool cross)
        {
            for (int i = 0; i < VisualTreeHelper.GetChildrenCount(parent); i++)
            {
                DependencyObject child = VisualTreeHelper.GetChild(parent, i);

                if (child is not Button { Content: string glyph } button)
                {
                    Refresh(child, cross);
                    continue;
                }
                if (glyph == "\uE711" && cross)
                {
                    button.Content = glyph = "\uE8BB";
                    button.Height = 28;
                }
                if (glyph is "\uE921" or "\uE922" or "\uE923" or "\uE8BB")
                    button.Style = (Style)Application.Current.Resources[glyph == "\uE8BB" ? "WinCloseButton" : "WinButton"];
            }
        }
    }
}
