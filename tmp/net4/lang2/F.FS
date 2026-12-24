module T
open System
open System.IO
type Shape = Circle of float | Rect of float * float
type Person = { Name: string; Age: int }
let area = function Circle r -> Math.PI * r * r | Rect (w, h) -> w * h
let rec fib n = if n < 2 then n else fib (n - 1) + fib (n - 2)
let work = async { do! Async.Sleep 20
                   return 42 }
[<EntryPoint>]
let main argv =
    use o = new StreamWriter(@"D:\LANG\F.TXT")
    let say (s: string) = printfn "%s" s; o.WriteLine s
    say (sprintf "F# on %O, CLR %O" Environment.OSVersion Environment.Version)
    say (sprintf "areas %A" (List.map area [Circle 1.0; Rect (2.0, 3.0)]))
    say (sprintf "fib %d, async %d" (fib 20) (Async.RunSynchronously work))
    let p = { Name = "Ada"; Age = 36 }
    say (sprintf "%A" { p with Age = 37 })
    say ([1..10] |> List.filter (fun x -> x % 2 = 0) |> List.sumBy (fun x -> x * x) |> sprintf "even squares %d")
    say (seq { for i in 1..3 do yield! [i; i * 10] } |> Seq.map string |> String.concat " ")
    0
