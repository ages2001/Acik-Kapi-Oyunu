using System; using System.IO; using System.Linq; using System.Threading; using System.Collections.Generic;
class P { static int Fib(int n) { return n < 2 ? n : Fib(n - 1) + Fib(n - 2); }
 static void Main() { var w = new StreamWriter("D:\\LANG\\CS.TXT"); w.WriteLine("C#: CLR {0}, {1}", Environment.Version, Environment.OSVersion);
  int r = 0; var t = new Thread(() => r = Fib(27)); t.Start(); t.Join(); w.WriteLine("thread: Fib(27) = {0} {1}", r, r == 196418 ? "right" : "WRONG");
  w.WriteLine("LINQ: " + string.Join(",", Enumerable.Range(1, 10).Where(x => x % 3 == 0).Select(x => (x * x).ToString()).ToArray()));
  File.WriteAllText("D:\\LANG\\T.TMP", "\u011f\u00fc\u015f\u0130"); w.WriteLine("file: " + (File.ReadAllText("D:\\LANG\\T.TMP") == "\u011f\u00fc\u015f\u0130" ? "right" : "WRONG")); try { throw new InvalidOperationException("thrown"); } catch (Exception e) { w.WriteLine("exception: " + e.Message); } w.Close(); } }
