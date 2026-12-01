# TODO

* The expression evaluator is lenient: it does not require a closing `)` and ignores trailing
  junk, so `$A $B` evaluates only `$A`, and `&&` / `||` have no precedence (left to right).
  Tightening it could break existing scripts, so that is your call.
* Unknown command line options are silently ignored.
* `V_AppendSlash` reports a fatal error when the buffer is too small, by design.
* Visual Studio, Xbox 360 and PS3 generators are Windows-only.
