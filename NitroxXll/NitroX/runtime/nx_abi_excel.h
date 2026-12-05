// nx_abi_excel.h -- the two Excel ABIs, against Microsoft's real XLOPER types.
//
// nx_host.h includes this when NX_HAS_EXCEL is defined, in place of the
// PortableCell declarations it uses otherwise. Those two files are the whole of
// what the 160 generated adapters know about the host.
//
// ---------------------------------------------------------------------------
// Why these three types and not others
//
// The model registers every oper argument as `Q` (Excel 4: `P`), which is an
// XLOPER passed by pointer with references already coerced to values, so
// `Oper` is a pointer to const. It registers every text argument -- including
// all 43 handle types -- as `C%` (Excel 4: `C`), a null-terminated string,
// which is why `Text` is a plain character pointer and why a handle arrives as
// text rather than as a number. The return type is `U` (Excel 4: `R`), a
// pointer to an XLOPER the add-in owns.
//
// Those are the model's own registration strings, reproduced byte-for-byte by
// `xllgen validate`; they are not a choice being made here.
//
// ---------------------------------------------------------------------------
// One trap worth knowing about
//
// xll's ensure.h defines `ensure` as a function-like macro, and nx::Value has a
// member function of that name. A translation unit that includes both xll.h and
// nx_host.h must `#undef ensure` between them. nx_host_xll.cpp is the only such
// file and says so at the point it does it.

#ifndef __NX_ABI_EXCEL_H__
#define __NX_ABI_EXCEL_H__

// Reason: pulled in here rather than left to the including file. XLCALL.H says
// in its own header comment that <Windows.h> must precede it, and getting that
// order wrong produces a page of errors about undeclared types rather than
// anything that names the real problem.
//
// WIN32_LEAN_AND_MEAN is not set: xll's headers use Shlwapi and the registry
// API, and this header is included alongside them everywhere it is used at all.
#include <Windows.h>

#include "XLCALL.H"

namespace nx {

/// Excel 4: char* strings, XLOPER. 32-bit Excel's ABI, kept because the model
/// registers both and the generator emits both; nothing has exercised it.
struct Abi4 {
	using Text = const char*;
	using Oper = const XLOPER*;
	using Ret = LPXLOPER;
};

/// Excel 12: XCHAR* strings, XLOPER12. The 64-bit one, and the only one any
/// current Excel calls.
struct Abi12 {
	using Text = const wchar_t*;
	using Oper = const XLOPER12*;
	using Ret = LPXLOPER12;
};

}  // namespace nx

#endif /* __NX_ABI_EXCEL_H__ */
