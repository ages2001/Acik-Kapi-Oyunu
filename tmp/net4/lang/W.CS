using System; using System.Drawing; using System.Windows.Forms;
class F : Form { TextBox t = new TextBox(); ListBox l = new ListBox(); int n;
 F() { Text = "Made with csc.exe on this machine"; ClientSize = new Size(420, 230); var b = new Button { Text = "&Add", Left = 320, Top = 14, Width = 85 }; t.SetBounds(12, 15, 300, 20); l.SetBounds(12, 45, 300, 170); b.Click += (s, e) => { l.Items.Add((++n) + ": " + t.Text); t.Clear(); t.Focus(); }; AcceptButton = b; Controls.AddRange(new Control[] { t, b, l }); }
 [STAThread] static void Main() { Application.EnableVisualStyles(); Application.Run(new F()); } }
