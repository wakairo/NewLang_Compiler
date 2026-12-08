# P2175 independent preparation

Pin 6d0e2d7fbe4780fad1889c5fc38d2f9204467dea, Draft17.47. These
are P's own read-only baseline fixtures prepared before C discloses the
independent R gate. The values below describe whichever path the runtime
condition takes. At CHECK the same edge must tie its actual result package
to its actual post-state even when the common abstraction is Unknown.

- two-updates returns displaced fields (51,23) on both edges. Its current
  fields and chosen tags are (281,89,31) and (491,143,93), with serial 67
  and unchanged caller original (51,23). The target is the direct child
  entry. The fixed descendants of that child change along with its
  ancestors, and the unrelated serial child retains its fact.
- normal-and-return reports previous 107 and serial 131 in all four
  invocations. Current/exit marker are (197,1), (277,0), (571,0), (631,2).
  The local continuation takes only the sole normal edge in each function;
  both explicit exits close their loans before Return. Caller keeps 107.
- return-both-updates observes (73,127,19) or (73,179,19) at the function
  boundary. Neither arm supplies an IF continuation. Caller keeps 73.

At the untouched compiler I expect an analysis-precision refusal for each
of these combinations. Newly qualified CHECK does not predict C17 support.
