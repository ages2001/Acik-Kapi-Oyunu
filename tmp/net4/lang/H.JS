import System; import System.IO;
var w = new StreamWriter("D:\\LANG\\JS.TXT"); var a = [3, 1, 2]; a.sort(); w.WriteLine("JScript.NET: " + a.join("-") + " " + Math.max(4, 9)); w.Close();
