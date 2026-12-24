using System; using System.IO; using System.Runtime.InteropServices.CustomMarshalers;
class P { static void Main() { string s; try { s = "ok " + EnumeratorToEnumVariantMarshaler.GetInstance(""); } catch (Exception e) { s = e.ToString(); } File.WriteAllText("C:\\CM.TXT", s); Console.WriteLine(s); } }
