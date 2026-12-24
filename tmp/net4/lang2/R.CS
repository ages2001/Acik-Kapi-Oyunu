using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;

abstract class Shape { public abstract double Area { get; } }
sealed class Circle : Shape { public double R { get; } public Circle(double r) => R = r; public override double Area => Math.PI * R * R; public void Deconstruct(out double r) => r = R; }
sealed class Rect : Shape { public double W { get; } public double H { get; } public Rect(double w, double h) => (W, H) = (w, h); public override double Area => W * H; public void Deconstruct(out double w, out double h) => (w, h) = (W, H); }
readonly struct Money { public decimal V { get; } public Money(decimal v) => V = v; public static Money operator +(Money a, Money b) => new Money(a.V + b.V); public override string ToString() => $"{V:0.00}"; }
static class P
{
    static string Say(Shape s) => s switch { Circle(var r) when r > 10 => "big circle", Circle c => $"circle {c.R}", Rect(var w, var h) when w == h => $"square {w}", Rect r => $"rect {r.W}x{r.H}", null => "nothing", _ => "?" };
    static async Task<int> Slow(int n) { await Task.Delay(50); return n * n; }
    static IEnumerable<int> Fib() { int a = 0, b = 1; while (true) { yield return a; (a, b) = (b, a + b); } }
    static async Task<int> Main(string[] args)
    {
        using var o = new StreamWriter(@"D:\LANG\R.TXT") { AutoFlush = true };
        void W(string s) { Console.WriteLine(s); o.WriteLine(s); }
        W($"C# compiled by Roslyn on {Environment.OSVersion}, CLR {Environment.Version}");
        foreach (var s in new Shape[] { new Circle(3), new Circle(11), new Rect(2, 2), new Rect(2, 5), null }) W(Say(s));
        var sum = (await Task.WhenAll(Enumerable.Range(1, 10).Select(Slow))).Sum();
        W($"sum of squares {sum} (385)");
        W(string.Join(" ", Fib().Skip(5).Take(8)));
        var t = (name: "tuple", n: 7); W($"{t.name} {t.n}, {new Money(1.5m) + new Money(2.25m)}");
        string x = null; W($"null: {x?.Length ?? -1}, {nameof(Main)}, {0b1010_1010}, {1_000_000:N0}");
        var q = from w in "the quick brown fox jumps over the lazy dog".Split(' ') group w by w.Length into g orderby g.Key select $"{g.Key}:{g.Count()}"; W(string.Join(" ", q));
        dynamic d = new System.Dynamic.ExpandoObject(); d.A = 5; d.B = 6; W($"dynamic {d.A * d.B}");
        try { throw new InvalidOperationException("thrown"); } catch (Exception e) when (e.Message == "thrown") { W("filter caught " + e.GetType().Name); }
        W("ok"); return 0;
    }
}
