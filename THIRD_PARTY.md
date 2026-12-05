# Third-party code

Everything in this repository that NitroX Consulting did not write, with its licence and what
it is used for.

## ALGLIB 1.2.1

| | |
|---|---|
| Files | `CommonSources/Implementation/ap.{h,cpp}`, `lu.{h,cpp}`, `inv.{h,cpp}`, `trinverse.{h,cpp}` |
| Copyright | © 2003–2008 Sergey Bochkanov; LAPACK-derived portions © University of Tennessee, University of California Berkeley, NAG Ltd. |
| Licence | **BSD-3-Clause** — version 1.2.1 predates ALGLIB's move to GPL/commercial dual licensing |
| Used for | `rmatrixinverse`, reached only from `SquareMatrix::invert` for n > 3 |
| Size | ~3,205 lines |

Built as a separate `nitrox_alglib` target with warnings disabled, so vendored code is never
mistaken for ours in the warning budget.

⚠ **This dependency is one call deep and may be dropped:** the single `rmatrixinverse` call
could be replaced with a small LU solve, removing ALGLIB entirely; this section would go with
it.

## xlladdins/xll

| | |
|---|---|
| Files | `third_party/xll/` — 30 files, 5,101 lines |
| Upstream | https://github.com/xlladdins/xll |
| Pinned commit | `481178bced1022f0b36b582388b79a6eabe1a11f` (2023-11-27) |
| Copyright | © 2022 xlladdins |
| Licence | **MIT** — verbatim in `third_party/xll/LICENCE.md` |
| Used for | the Excel add-in runtime: registration, argument and result types, handles |

Modified: three defects, two fixed and one deliberately not, each marked with a `NITROX`
comment. See [`third_party/xll/README.md`](third_party/xll/README.md).

## Microsoft Excel XLL SDK — *referenced, not redistributed*

`XLCALL.H`, `XLCALL.CPP` and `XLCALL32.LIB` are **not** in this repository. The Excel 2013 XLL
SDK redistribution terms cover those files specifically, so they are obtained from Microsoft
under their own EULA and located at build time via `NITROX_XLCALL_DIR`. Upstream `xll` ships
copies; those were excluded when vendoring. The compiled `.xll` is not restricted.

## Checked and not present

No Numerical Recipes code is present; `Spline.cpp` and `Matrix.cpp` were checked and are
original 0-based code.
