using System;
using System.Collections.ObjectModel;
using System.Windows;
namespace Msb
{
    public class Note { public int No { get; set; } public string Text { get; set; } public string Time { get; set; } }
    public partial class Main : Window
    {
        readonly ObservableCollection<Note> notes = new ObservableCollection<Note>();
        public Main() { InitializeComponent(); DataContext = notes; Put("Compiled with MSBuild and the XAML compiler"); Put("on " + Environment.OSVersion.Version + ", CLR " + Environment.Version); Box.Focus(); }
        void Put(string t) { notes.Add(new Note { No = notes.Count + 1, Text = t, Time = DateTime.Now.ToString("HH:mm:ss") }); }
        void OnAdd(object s, RoutedEventArgs e) { if (Box.Text.Length > 0) Put(Box.Text); Box.Clear(); Box.Focus(); }
    }
}
