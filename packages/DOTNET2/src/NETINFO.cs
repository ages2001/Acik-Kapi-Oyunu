// NETINFO - .NET Framework validation app for RetroExtender - by the Retro Driver Consortium (initial development: ages2001)
// Shows the CLR version, the OS the runtime sees, a generic collection, LINQ-free
// lambda-less delegates (C# 2) and a WinForms window: proof that the runtime,
// the BCL and System.Windows.Forms all work on the host.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;

class NetInfo : Form
{
    NetInfo()
    {
        Text = "RetroExtender .NET test";
        ClientSize = new Size(460, 170);
        List<int> l = new List<int>();
        for (int i = 1; i <= 6; i++) l.Add(i * 7);
        Label t = new Label();
        t.Dock = DockStyle.Fill;
        t.Font = new Font("Arial", 11);
        t.Text = "CLR " + Environment.Version + "\r\n" +
                 "OS: " + Environment.OSVersion + "\r\n" +
                 "Generic List<int>: " + string.Join(",", l.ConvertAll<string>(delegate(int x) { return x.ToString(); }).ToArray()) + "\r\n" +
                 "6 x 7 = " + (6 * 7) + "\r\nWinForms OK";
        Controls.Add(t);
        try {
            System.IO.File.WriteAllText(@"C:\REXT\NETINFO.TXT", t.Text);
        } catch (Exception) { }
    }
    [STAThread]
    static void Main() { Application.Run(new NetInfo()); }
}
