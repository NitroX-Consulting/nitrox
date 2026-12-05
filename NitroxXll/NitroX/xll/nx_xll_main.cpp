// nx_xll_main.cpp -- the add-in's entry point and its registration table walk.
//
// Excel loads this DLL, calls xlAutoOpen, and everything NitroX offers a
// worksheet is registered from here: all 160 functions of the model, straight
// out of the generated `kRegistrations` table, plus three diagnostics of our
// own in a category of their own.
//
// The functions themselves are elsewhere. An adapter in generated/ decodes the
// arguments and calls a body in impl/; the backend that turns an XLOPER into
// something those adapters understand is nx_host_xll.cpp. This file is only
// the door.
//
// --------------------------------------------------------------------------
// Why this does not use xll::AddIn and xll::Register
//
// It registers through `nx_register()` below rather than declaring `AddIn`
// objects and letting `xlAutoOpen` walk `AddIn::Map`. Three reasons, all found
// by trying it the other way first:
//
//  1. `xll::Register` reports a rejected registration with
//     `Excel(xlcAlert, ...)` -- a MODAL dialog, inside xlAutoOpen. Excel's
//     `Application.DisplayAlerts = false` does not suppress it, because it is a
//     macro-sheet alert rather than an Excel UI alert. Any unattended run --
//     CI, or driving Excel over COM to check a workbook -- stops dead on a box
//     nobody is there to click. A registration failure has to be a log line.
//
//  2. `xlAutoOpen` calls `ensure(Register(arg))`, which throws on the first
//     rejection and abandons the rest. With 160 functions coming from one
//     table, "the first one failed" is a far less useful diagnostic than
//     "these three of 160 failed, and here is the return code for each". That
//     is not hypothetical: the first run of the full table registered 0 of 160,
//     and seeing every one of them fail the same way is what identified the
//     cause as a missing export rather than a bad type string.
//
//  3. `AddIn::Map` is keyed and ordered by Excel name, and `xll::Args` is a
//     builder meant for hand-written add-ins. Ours are already generated as
//     data in `kRegistrations`, with the type text, argument help and flags the
//     model specifies. Rebuilding that data into `Args` objects at load time,
//     to have `Register` take it apart again, adds a lossy round trip between
//     the generator and Excel for no gain.
//
// What is kept from xll is everything below registration: the OPER type, the
// Excelv wrappers, and xlAutoOpen/xlAutoClose/xlAutoFree12.

#include "xll.h"

#include "nx_registrations.gen.h"

#include <cstdio>
#include <string>
#include <vector>

// Reason: declared here rather than by including nx_host.h, which cannot share
// a translation unit with xll.h -- xll's `ensure` macro breaks nx::Value's
// member of the same name (see nx_host_xll.cpp). This is the one contract
// member a probe needs, defined in nx_host_xll.cpp.
namespace nx {
std::size_t handle_count();
std::size_t sweep_after_calculation();  // xll backend only, not in nx_host.h
}

using namespace xll;

namespace {

// --------------------------------------------------------------------------
// diagnostics
// --------------------------------------------------------------------------

/// Where load-time diagnostics go.
///
/// Reason: a file rather than a dialog. Everything in this file runs inside
/// xlAutoOpen, where there is no safe way to ask a question and often nobody to
/// answer it. `%TEMP%\nitrox_xll.log` is readable afterwards by a human or by
/// the script that drove Excel, which is what a diagnostic is for.
std::string log_path()
{
	char temp[MAX_PATH] = { 0 };
	const DWORD n = GetTempPathA(MAX_PATH, temp);

	return (n > 0 && n < MAX_PATH) ? std::string(temp) + "nitrox_xll.log"
								   : std::string("nitrox_xll.log");
}

void log_line(const std::string& text)
{
	// Reason: opened and closed per line rather than held. A handle kept open
	// across xlAutoOpen would still be open if a later registration crashed
	// Excel, and the last line -- the one naming what failed -- is exactly the
	// one that would be lost unflushed.
	if (FILE* f = nullptr; fopen_s(&f, log_path().c_str(), "a") == 0 && f) {
		fputs(text.c_str(), f);
		fputc('\n', f);
		fclose(f);
	}
}

// --------------------------------------------------------------------------
// registration
// --------------------------------------------------------------------------

/// One thing to register. A flattened `Registration` with the bits xlfRegister
/// wants, so the probes and the generated table can go through one path.
struct Registrand {
	const char* type_text = "";     ///< return type then one char per argument
	const char* procedure = "";     ///< the exported symbol, exactly as exported
	const char* function_text = ""; ///< the name a cell formula uses
	const char* argument_text = ""; ///< comma-separated argument names
	const char* category = "";
	const char* help = "";
	std::vector<std::string> arg_help;
	int macro_type = 1;             ///< 1 = worksheet function, 2 = macro
};

/// Excel's limit on any one string handed to xlfRegister.
///
/// Reason: not a guess. Exceed it and the whole registration is refused, so a
/// single over-long argument description costs the function rather than the
/// description. Several of the model's help strings are well past it -- the
/// Bermudan ones especially -- because a .chm topic had no such limit.
constexpr int kMaxRegisterString = 255;

std::string clamp_for_excel(std::string s, std::size_t& clamped)
{
	if (s.size() <= static_cast<std::size_t>(kMaxRegisterString))
		return s;

	++clamped;
	s.resize(kMaxRegisterString - 1);
	s.push_back('\xE2');  // an ellipsis, so a truncated help says it is truncated
	return s;
}

/// Split the generated NUL-separated argument help into one string per argument.
///
/// Reason: `arg_help` is a single `const char*` pointing at a literal that holds
/// `arg_count` NUL-terminated strings back to back -- the shape xlfRegister's
/// own argument list wants, and the shape the generator emits. Reading it as one
/// C string would stop at the first argument.
std::vector<std::string> split_nul(const char* p, std::size_t count, std::size_t& clamped)
{
	std::vector<std::string> out;
	out.reserve(count);
	if (p == nullptr)
		return out;

	for (std::size_t i = 0; i < count; ++i) {
		std::string one(p);       // up to the next NUL
		p += one.size() + 1;      // and step over it
		out.push_back(clamp_for_excel(std::move(one), clamped));
	}
	return out;
}

/// Register one function, and say so if Excel refuses.
///
/// Returns true on success. Never alerts, never throws: a rejection is a log
/// line and a false, so the caller can carry on and report the whole picture.
bool nx_register(const OPER& module_text, const Registrand& r)
{
	// xlfRegister takes a fixed 10 leading arguments, then one help string per
	// function argument, then a trailing empty one.
	//
	// Reason for the trailing empty: Microsoft's own documented workaround for
	// the Function Wizard truncating the last argument's description. Without
	// it the final argument's help loses characters in the wizard.
	// https://learn.microsoft.com/en-us/office/client-developer/excel/known-issues-in-excel-xll-development
	std::vector<OPER> args;
	args.reserve(11 + r.arg_help.size());

	args.push_back(module_text);
	args.push_back(OPER(r.procedure));
	args.push_back(OPER(r.type_text));
	args.push_back(OPER(r.function_text));
	args.push_back(OPER(r.argument_text));
	args.push_back(OPER(r.macro_type));
	args.push_back(OPER(r.category));
	args.push_back(OPER(""));  // shortcut text: functions have none
	args.push_back(OPER(""));  // help topic
	args.push_back(OPER(r.help));
	for (const auto& h : r.arg_help) {
		args.push_back(OPER(h.c_str()));
	}
	args.push_back(OPER(""));

	std::vector<XLOPERX*> argv;
	argv.reserve(args.size());
	for (auto& a : args) {
		argv.push_back(&a);
	}

	XLOPERX register_id = { .xltype = xltypeNil };
	const int ret = traits<XLOPERX>::Excelv(
		xlfRegister, &register_id, static_cast<int>(argv.size()), argv.data());

	const bool ok = (ret == xlretSuccess && register_id.xltype == xltypeNum);
	if (!ok) {
		// Reason: both numbers are reported. `ret` is Excel's call-level verdict
		// (xlretSuccess, xlretInvXlfn, xlretInvCount, ...) and the xltype is
		// what came back in the result -- a call can succeed and still hand back
		// an error rather than a register id, and the two failures have
		// different causes.
		char buf[512];
		std::snprintf(buf, sizeof buf,
					  "  FAILED %-24s proc=%-28s type=%-10s xlretcode=%d xltype=0x%x",
					  r.function_text, r.procedure, r.type_text, ret,
					  static_cast<unsigned>(register_id.xltype));
		log_line(buf);
	}

	return ok;
}

// --------------------------------------------------------------------------
// the probes
// --------------------------------------------------------------------------

// Reason: an add-in function returning a pointer hands Excel memory that must
// outlive the return. A function-local static is the usual answer and is what
// xll's own samples do; `thread_local` rather than plain `static` because
// nothing here holds the sheet still, and two threads sharing one return slot
// is a data race that shows up as a garbled cell rather than a crash.
//
// The library's curve caches carry the same hazard (filled lazily, without
// synchronisation), which is why none of these probes, nor any model
// function, is registered thread-safe.
thread_local OPER gReturn;

/// The category Excel files the probes under.
///
/// Not one of the model's eighteen: these are not model functions and should
/// not appear beside them when the real registrations land.
constexpr const char* kProbeCategory = "NitroxDiagnostics";

/// Exported and registered under the same name; see the registration in nx_auto_open.
constexpr const char* kCalcEndedHandler = "nx_on_calc_ended";

}  // namespace

// The probes are `extern "C"` so that the name Excel is given is the name the
// DLL exports, with no mangling in between. The 320 generated adapters are
// `extern "C"` too (see nx_exports.gen.h), so this is the same lookup the real
// registrations will do rather than a special case that proves nothing.
extern "C" {

__declspec(dllexport) LPXLOPER12 WINAPI nx_probe_ping(void)
{
	// Reason: built from __DATE__/__TIME__ rather than a version resource
	// because `nx::host_info()` -- the contract member that answers
	// FileVersion/CompanyName/FileName -- is part of the backend that does not
	// exist yet. NitroX_VersionInfo is its only real caller and is not
	// registered here.
	gReturn = OPER("NitroX xll backend alive -- built " __DATE__ " " __TIME__);

	return &gReturn;
}

__declspec(dllexport) double WINAPI nx_probe_regcount(void)
{
	return static_cast<double>(NitroX::kRegistrationCount);
}

__declspec(dllexport) LPXLOPER12 WINAPI nx_probe_regname(double index)
{
	// Reason: the cast is guarded rather than trusted. `index` arrives from a
	// cell, so it can be negative, fractional or enormous, and reading
	// kRegistrations out of bounds here would be exactly the class of defect
	// the catch-all adapters and the named bounds exist to remove. A probe is not
	// an excuse to reintroduce it.
	//
	// The !(index >= 0) spelling rather than (index < 0) is deliberate: it also
	// rejects a NaN, which compares false against everything.
	if (!(index >= 0) || index >= static_cast<double>(NitroX::kRegistrationCount)) {
		gReturn = ErrNA;

		return &gReturn;
	}

	gReturn = OPER(NitroX::kRegistrations[static_cast<std::size_t>(index)].name);

	return &gReturn;
}

__declspec(dllexport) double WINAPI nx_probe_handlecount(void)
{
	return static_cast<double>(nx::handle_count());
}

/// Excel runs this when a calculation ends (xleventCalculationEnded).
///
/// Reason: frees the handles a formula made and consumed in the same breath --
/// `=nxSwap.EndDate(nxSwap.VanillaInit(...))` -- which no cell shows and no
/// later call can name. Without it the USD demo workbook grew by 113 objects
/// on every full recalculation. See HandleTable::SweepPending.
///
/// A command, not a function: it reads other cells, which a command may.
__declspec(dllexport) int WINAPI nx_on_calc_ended(void)
{
	try {
		nx::sweep_after_calculation();
	}
	catch (...) {
		// Reason: nothing may escape into Excel's event loop. A failed sweep
		// leaves the handles in place, which is the old behaviour, not harm.
		log_line("  sweep after calculation threw; handles kept");
	}
	return 1;
}

}  // extern "C"

// --------------------------------------------------------------------------
// xlAutoOpen
// --------------------------------------------------------------------------

namespace {

int nx_auto_open()
{
	log_line("");
	log_line("=== NitroX.xll xlAutoOpen ===");

	// Reason: xll declares add-in functions of its own -- XLL.ALERT.LEVEL plus
	// three XLL_ALERT_* constants, all in error.cpp -- as static AddIn objects,
	// and xlAutoOpen registers everything in AddIn::Map immediately after this
	// hook returns. Clearing the map is one fix for two problems.
	//
	// They are not NitroX's functions. They would show up in the add-in's
	// function list under a category "XLL", beside the model's eighteen, which
	// is not something a user of this add-in should be offered.
	//
	// And XLL.ALERT.LEVEL does not register at all. Its procedure is a
	// C++-linkage name, which xll asks Excel for as "?xll_alert_level_", and
	// Excel refuses it -- the same failure the probes below hit until they were
	// made extern "C". xll reports it with Excel(xlcAlert, ...): a MODAL dialog,
	// on every single load, which Application.DisplayAlerts = false does not
	// suppress. It is what stopped the first run of this add-in dead.
	//
	// This is a fourth upstream defect, alongside three known ones in
	// handle.h. Clearing the map here rather than editing the vendored source
	// keeps that copy at its pinned commit and keeps the decision where its
	// reason is written down.
	AddIn::Map.clear();

	// Reason: xlGetName is how an add-in learns its own path, and xlfRegister's
	// first argument has to be that path. It is only answerable from inside a
	// callback, which is why it is read here rather than cached at load.
	const OPER module_text = Excel(xlGetName);
	log_line("  module: " + module_text.to_string());

	// ---------------------------------------------------------------------
	// the model's 160
	// ---------------------------------------------------------------------
	std::size_t ok = 0;
	std::size_t clamped = 0;
	for (std::size_t i = 0; i < NitroX::kRegistrationCount; ++i) {
		const NitroX::Registration& reg = NitroX::kRegistrations[i];

		Registrand r;
		r.type_text = reg.types12;
		r.procedure = reg.entry12;
		r.function_text = reg.name;
		r.argument_text = reg.args;
		r.category = reg.category;
		r.help = reg.help;
		r.arg_help = split_nul(reg.arg_help, reg.arg_count, clamped);
		r.macro_type = reg.macro ? 2 : 1;

		if (nx_register(module_text, r)) {
			++ok;
		}
	}

	char line[256];
	std::snprintf(line, sizeof line, "  registered %zu of %zu model functions",
				  ok, NitroX::kRegistrationCount);
	log_line(line);
	if (clamped != 0) {
		std::snprintf(line, sizeof line,
					  "  NOTE: %zu help string(s) clamped to %d characters",
					  clamped, kMaxRegisterString);
		log_line(line);
	}

	// ---------------------------------------------------------------------
	// the diagnostics
	// ---------------------------------------------------------------------
	const std::vector<Registrand> probes = {
		{ "U", "nx_probe_ping", "NITROX.PING", "", kProbeCategory,
		  "Returns a string if the NitroX add-in is loaded. Diagnostic only.", {} },
		{ "B", "nx_probe_regcount", "NITROX.REGCOUNT", "", kProbeCategory,
		  "Number of functions in the generated registration table. Expect 160.", {} },
		{ "UB", "nx_probe_regname", "NITROX.REGNAME", "index", kProbeCategory,
		  "Excel name of one row of the generated registration table. Diagnostic only.",
		  { "0-based row of the registration table." } },
		// Reason: volatile ("!"), so a recalculation refreshes it. It has no
		// arguments, so Excel would otherwise compute it once and never again,
		// and the number it exists to show -- the table growing -- would freeze.
		{ "B!", "nx_probe_handlecount", "NITROX.HANDLECOUNT", "", kProbeCategory,
		  "Number of live NitroX handles in this Excel session. Diagnostic only.", {} },
	};

	std::size_t registered = 0;
	for (const auto& p : probes) {
		if (nx_register(module_text, p)) {
			++registered;
		}
	}

	std::snprintf(line, sizeof line, "  registered %zu of %zu diagnostics",
				  registered, probes.size());
	log_line(line);

	// ---------------------------------------------------------------------
	// the calculation-ended handler
	// ---------------------------------------------------------------------
	// Reason: the exported and registered names are the same string, as in
	// the SDK's own event sample. xlEventRegister asks for the name "as it
	// appears in the DLL code" and is not explicit about which of the two it
	// means; making them equal removes the question.
	Registrand handler;
	handler.type_text = "J";
	handler.procedure = kCalcEndedHandler;
	handler.function_text = kCalcEndedHandler;
	handler.category = kProbeCategory;
	handler.help = "Frees NitroX handles a calculation made and nobody shows.";
	handler.macro_type = 2;
	if (nx_register(module_text, handler)) {
		XLOPERX res = { .xltype = xltypeNil };
		OPER proc(kCalcEndedHandler);
		OPER event(xleventCalculationEnded);
		XLOPERX* ev_args[] = { &proc, &event };
		const int ret = traits<XLOPERX>::Excelv(xlEventRegister, &res, 2, ev_args);
		std::snprintf(line, sizeof line, "  calculation-ended handler: xlretcode=%d result=%g",
					  ret, res.xltype == xltypeNum ? res.val.num
						   : res.xltype == xltypeInt ? static_cast<double>(res.val.w) : -1.0);
		log_line(line);
	}

	// Reason: returns 1 (carry on) even when a registration failed. Returning 0
	// makes Excel abandon the whole add-in, which turns one bad type string into
	// "NitroX does not load" with nothing on screen to say why. The log says
	// what failed; the functions that did register still work.
	return 1;
}

/// Take the calculation-ended handler back before the DLL goes.
///
/// Reason: Excel would otherwise keep an event pointing at a command in an
/// unloaded DLL. The page for xlEventRegister does not say how to unregister;
/// a missing procedure is the conventional spelling, and the result is
/// logged rather than trusted. scripts/check-xll-loads.ps1 unloads the
/// add-in and recalculates to catch a handler left behind.
int nx_auto_close()
{
	XLOPERX res = { .xltype = xltypeNil };
	XLOPERX missing = { .xltype = xltypeMissing };
	OPER event(xleventCalculationEnded);
	XLOPERX* ev_args[] = { &missing, &event };
	const int ret = traits<XLOPERX>::Excelv(xlEventRegister, &res, 2, ev_args);
	char line[128];
	std::snprintf(line, sizeof line, "  calculation-ended handler removed: xlretcode=%d", ret);
	log_line(line);
	return 1;
}

Auto<CloseBefore> xac_nitrox(nx_auto_close);

// Runs before xlAutoOpen registers anything from AddIn::Map -- which is empty,
// since this add-in declares no AddIn objects.
Auto<Open> xao_nitrox(nx_auto_open);

}  // namespace
