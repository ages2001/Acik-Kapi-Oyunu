// DT.EXE by ages2001: assemblies with native code in them (System.Data, System.Transactions)
using System; using System.Data; using System.IO; using System.Data.SqlClient; using System.Transactions;
class P { static StreamWriter o;
 static void T(string n, Func<string> f) { string r; try { r = f(); } catch (Exception e) { r = "FAILED " + e.ToString(); } o.WriteLine(n + ": " + r); o.Flush(); }
 static int Main(string[] a) { o = new StreamWriter(a.Length > 0 ? a[0] : "DT.TXT"); o.WriteLine(Environment.Version);
  T("table", A); T("connection", B); T("scope", C); T("open", D); o.Close(); return 0; }
 static string A() { var t = new DataTable("x"); t.Columns.Add("n", typeof(int)); t.Columns.Add("s", typeof(string)); for (int i = 0; i < 5; i++) t.Rows.Add(i, "row " + i); var w = new StringWriter(); t.WriteXml(w); return t.Select("n > 2").Length + " rows, xml " + w.ToString().Length; }
 static string B() { var c = new SqlConnection("Data Source=127.0.0.1,1;Integrated Security=false;User ID=a;Password=b;Connect Timeout=3"); return c.State + " " + c.ConnectionTimeout; }
 static string C() { using (var s = new TransactionScope()) { var x = Transaction.Current; s.Complete(); return x.IsolationLevel.ToString(); } }
 static string D() { try { using (var c = new SqlConnection("Data Source=127.0.0.1,1;User ID=a;Password=b;Connect Timeout=5")) c.Open(); return "opened?"; } catch (SqlException e) { return "SqlException " + e.Number + " " + e.Message; } }
}
