// nx_host_xll.cpp -- the Excel backend for the nx_host.h contract.
//
// The other implementation of the same header as nx_host_portable.cpp, and the
// one that ships. The 160 generated adapters speak only nx_host.h, so this file
// is the whole of what it takes to move them from an in-process test double
// onto real Excel: In<Abi> with eleven members, Out<Abi> with four,
// in_formula_wizard(), clear_handles() and host_info().
//
// ---------------------------------------------------------------------------
// It is deliberately a mirror of nx_host_portable.cpp
//
// Same section order, same helper names (deref, is_absent, extent, read_cell,
// read_scalar, Scalar<T>), same rule order inside each. That is so the two can
// be read side by side, because the *rules* they implement are meant to be
// identical and only the cell type differs -- one reads a PortableCell, this
// one reads an XLOPER.
//
// Those rules are not decoration. XLL+ applied the nx::Conv flags per argument
// and the model records them per argument, so whether a blank cell becomes the
// default, whether trailing empties are trimmed, and whether an empty range is
// an error are all observable behaviour. The ~1,500 checks in tests/ pin them
// against the portable backend; this file is only correct insofar as it agrees.
//
// The duplication is real and known. Factoring the rules into
// one header templated on a cell reader is the right end state, but doing it
// before the second implementation existed would have been guessing at the
// seam. It exists now.
//
// ---------------------------------------------------------------------------
// Handles are text, not HANDLEX
//
// The obvious design is xll::handle<T> on a HANDLEX -- a double -- which would
// avoid the old 64-bit pointer truncation. This backend keeps handles as text
// instead, and avoids the truncation anyway. Three reasons:
//
//  1. The contract says text. In<Abi>::handle takes `typename Abi::Text`, and
//     the model registers all 43 handle types as C%. Moving to a double is a
//     change to NitroX.model.xml, to the generator, and to all 160 adapters --
//     it is not a backend change, and doing it here would mean the backend no
//     longer implements the header it is supposed to implement.
//
//  2. The truncation was never really about the width of the cell. It was about
//     `(long)ptr` -- a pointer narrowed to 32 bits. Nothing here stores a
//     pointer in a cell at all: the cell holds a key into a table this file
//     owns, and the pointer stays a shared_ptr<void> on our side. A key cannot
//     truncate.
//
//  3. It preserves what a handle cell looks like today, which matters because
//     there is still no golden workbook. A user opening a sheet sees the same
//     kind of value in the same cells.
//
// xll::handle's lifetime tricks are not used, so this file does its own, to
// match XLL+, which replaced a cell's handle when it recalculated (otherwise
// a handle would live until clear_handles()). The same idea as xll::handle --
// a recalculated cell frees what
// it showed -- plus a sweep when a calculation ends for handles a formula made
// and consumed. Both need a creator to read its own cell, which Excel allows
// only to a function registered '#'; see read_caller() and nx_handle_table.h.

#include "xll.h"

// Reason: xll's ensure.h defines `ensure` as a function-like macro expanding to
// an `if`, and nx::Value declares a member function of the same name. With the
// macro live, nx_host.h fails to parse with a syntax error on a line that looks
// perfectly well formed. Undefined here, between the two headers, because this
// is the only translation unit in which they meet -- the generated adapters see
// nx_host.h but never xll.h.
//
// Nothing below wants xll's ensure(); the backend reports failures through the
// contract's own channels, not by asserting.
#undef ensure

// nx_host.h pulls in <Windows.h> and XLCALL.H itself via nx_abi_excel.h, which
// NX_HAS_EXCEL selects.
#include "nx_host.h"
#include "nx_handle_table.h"

#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#pragma comment(lib, "Version.lib")

namespace nx {
namespace xllbe {

/// The XLOPER type behind an ABI, recovered from `Abi::Oper`.
template <class Abi>
using OperOf = std::remove_const_t<std::remove_pointer_t<typename Abi::Oper>>;

// ---------------------------------------------------------------------------
// strings
// ---------------------------------------------------------------------------

std::string from_wide(const wchar_t* s, std::size_t n)
{
	if (s == nullptr || n == 0)
		return std::string();

	const int need = ::WideCharToMultiByte(CP_UTF8, 0, s, static_cast<int>(n),
										   nullptr, 0, nullptr, nullptr);
	if (need <= 0)
		return std::string();

	std::string out(static_cast<std::size_t>(need), '\0');
	::WideCharToMultiByte(CP_UTF8, 0, s, static_cast<int>(n), out.data(), need,
						  nullptr, nullptr);
	return out;
}

std::wstring to_wide(const std::string& s)
{
	if (s.empty())
		return std::wstring();

	const int need = ::MultiByteToWideChar(CP_UTF8, 0, s.data(),
										   static_cast<int>(s.size()), nullptr, 0);
	if (need <= 0)
		return std::wstring();

	std::wstring out(static_cast<std::size_t>(need), L'\0');
	::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
						  out.data(), need);
	return out;
}

// ---------------------------------------------------------------------------
// reading one XLOPER
// ---------------------------------------------------------------------------

/// The type of a cell, with Excel's ownership bits masked off.
///
/// Reason: xlbitXLFree and xlbitDLLFree ride in the same field as the type and
/// say who frees the memory, not what the value is. Comparing xltype without
/// masking them is a bug that only shows up on the values Excel happens to flag,
/// which is a subset that varies with how the argument reached us.
template <class X>
int type_of(const X& x)
{
	return static_cast<int>(x.xltype) & ~(xlbitXLFree | xlbitDLLFree);
}

/// A counted Excel string as UTF-8. Both ABIs count in element 0.
inline std::string str_of(const XLOPER& x)
{
	const unsigned char* s = reinterpret_cast<const unsigned char*>(x.val.str);
	if (s == nullptr)
		return std::string();
	return std::string(reinterpret_cast<const char*>(s + 1), s[0]);
}

inline std::string str_of(const XLOPER12& x)
{
	const XCHAR* s = x.val.str;
	if (s == nullptr)
		return std::string();
	return from_wide(reinterpret_cast<const wchar_t*>(s + 1),
					 static_cast<std::size_t>(s[0]));
}

[[noreturn]] void reject(const char* name, const std::string& why)
{
	throw std::runtime_error(std::string("Error : argument ") + name + " " + why + ".");
}

template <class X>
const X& deref(const X* op)
{
	// Reason: a null Oper* means the adapter was handed nothing at all, which
	// is a caller bug rather than an omitted optional argument -- Excel passes
	// those as xltypeMissing.
	if (op == nullptr)
		throw std::runtime_error("Error : a null argument reached the NitroX adapter.");
	return *op;
}

template <class X>
bool is_absent(const X& o)
{
	const int t = type_of(o);
	return t == xltypeMissing || t == xltypeNil;
}

// ---------------------------------------------------------------------------
// scalars
// ---------------------------------------------------------------------------

template <class X, class T>
struct Scalar;

template <class X>
struct Scalar<X, double> {
	static bool read(const X& o, double& out)
	{
		switch (type_of(o)) {
		case xltypeNum:  out = o.val.num; return true;
		case xltypeBool: out = o.val.xbool ? 1.0 : 0.0; return true;
		case xltypeInt:  out = static_cast<double>(o.val.w); return true;
		default:         return false;
		}
	}
	static const char* wanted() { return "is not a number"; }
};

template <class X>
struct Scalar<X, long> {
	static bool read(const X& o, long& out)
	{
		double d = 0.0;
		if (!Scalar<X, double>::read(o, d))
			return false;
		out = static_cast<long>(d);
		return true;
	}
	static const char* wanted() { return "is not a number"; }
};

template <class X>
struct Scalar<X, bool> {
	static bool read(const X& o, bool& out)
	{
		switch (type_of(o)) {
		case xltypeBool: out = o.val.xbool != 0; return true;
		case xltypeNum:  out = o.val.num != 0.0; return true;
		case xltypeInt:  out = o.val.w != 0; return true;
		default:         return false;
		}
	}
	static const char* wanted() { return "is not a boolean"; }
};

template <class X>
struct Scalar<X, std::string> {
	static bool read(const X& o, std::string& out)
	{
		if (type_of(o) != xltypeStr)
			return false;
		out = str_of(o);
		return true;
	}
	static const char* wanted() { return "is not text"; }
};

// The handle arm is defined after the handle table, which it needs.
template <class X, class T>
struct Scalar<X, NxHandle<T>> {
	static bool read(const X& o, NxHandle<T>& out);
	static const char* wanted() { return "is not a live handle"; }
};

template <class T>
struct IsHandle : std::false_type {};

template <class T>
struct IsHandle<NxHandle<T>> : std::true_type {};

template <class T>
bool is_zero(const T& v)
{
	if constexpr (std::is_same_v<T, std::string>)
		return v.empty();
	else if constexpr (IsHandle<T>::value)
		return !static_cast<bool>(v.ptr);
	else
		return v == T();
}

/// What the scalar rules made of one value.
enum class Rule {
	Value,	  ///< `out` holds what the caller passed
	Default,  ///< a rule said: take the default
	Refused,  ///< unusable; `why` says how
};

/// The scalar conversion rules, in the order XLL+ applied them.
///
/// Shared by scalar()/opt_scalar(), which turn Refused into an error, and by
/// the choice probes, which turn it into "try the next branch".
template <class X, class T>
Rule scalar_rules(const X& o, unsigned conv, T& out, const char*& why)
{
	if (is_absent(o)) {
		// Reason: MissingToDefault is XLA_DEFAULT_EMPTY -- an omitted
		// argument, not a blank cell. BlankToDefault has always accepted
		// both here, so it is only consulted when BlankToDefault is off.
		if ((conv & Conv::BlankToDefault) != 0
			|| ((conv & Conv::MissingToDefault) != 0 && type_of(o) == xltypeMissing))
			return Rule::Default;
		why = "is required but was not supplied";
		return Rule::Refused;
	}

	if (!Scalar<X, T>::read(o, out)) {
		if ((conv & Conv::NonNumericToDefault) != 0)
			return Rule::Default;
		why = Scalar<X, T>::wanted();
		return Rule::Refused;
	}

	if ((conv & Conv::ZeroToDefault) != 0 && is_zero(out))
		return Rule::Default;

	return Rule::Value;
}

/// scalar_rules() for an argument that must be usable: false means "take the
/// default", and a refusal is an error naming the argument.
template <class X, class T>
bool read_scalar(const X& o, const char* name, unsigned conv, T& out)
{
	const char* why = nullptr;
	switch (scalar_rules<X, T>(o, conv, out, why)) {
	case Rule::Value:
		return true;
	case Rule::Default:
		return false;
	case Rule::Refused:
		break;
	}
	reject(name, why);
}

// ---------------------------------------------------------------------------
// ranges
// ---------------------------------------------------------------------------

template <class X>
unsigned multi_rows(const X& o)
{
	return static_cast<unsigned>(o.val.array.rows);
}

template <class X>
unsigned multi_cols(const X& o)
{
	return static_cast<unsigned>(o.val.array.columns);
}

template <class X>
const X& multi_at(const X& o, unsigned r, unsigned c)
{
	return o.val.array.lparray[r * multi_cols(o) + c];
}

/// The cells of a range, in reading order, after the extent rules.
///
/// A single cell is a one-element range: Excel lets a scalar stand in for a
/// range, and several functions are called that way.
template <class X>
std::vector<const X*> extent(const X& o, const char* name, unsigned conv)
{
	const bool multi = type_of(o) == xltypeMulti;

	std::vector<const X*> out;
	if (multi) {
		const unsigned n = multi_rows(o) * multi_cols(o);
		out.reserve(n);
		for (unsigned i = 0; i < n; ++i)
			out.push_back(&o.val.array.lparray[i]);
	}
	else if (!is_absent(o)) {
		out.push_back(&o);
	}

	if ((conv & Conv::VectorIsRow) != 0 && multi && multi_rows(o) > 1)
		reject(name, "must be a single row");
	if ((conv & Conv::VectorIsColumn) != 0 && multi && multi_cols(o) > 1)
		reject(name, "must be a single column");

	// Trailing cells are dropped before anything is converted, which is what
	// makes a range selected generously -- a whole column, say -- usable.
	const bool onNil = (conv & Conv::TruncateOnNil) != 0;
	const bool onBlank = (conv & Conv::TruncateOnBlank) != 0;
	const bool onZero = (conv & Conv::TruncateOnZero) != 0;
	if (onNil || onBlank || onZero) {
		while (!out.empty()) {
			const X& last = *out.back();
			const int t = type_of(last);
			// Reason: Excel has one empty, not two. The portable backend
			// separates Missing (the argument was not passed) from Blank (an
			// empty cell inside a range); inside an xltypeMulti both arrive as
			// xltypeNil, and xltypeMissing does not occur there at all. So
			// either flag has to accept xltypeNil, or a range trimmed under
			// TruncateOnNil alone would keep its trailing empties.
			const bool nil = (t == xltypeMissing || t == xltypeNil);
			const bool blank = nil;
			const bool zero = (t == xltypeNum && last.val.num == 0.0)
						   || (t == xltypeStr && str_of(last).empty());
			if ((onNil && nil) || (onBlank && blank) || (onZero && zero))
				out.pop_back();
			else
				break;
		}
	}

	if (out.empty() && (conv & Conv::RejectNullArray) != 0)
		reject(name, "cannot be empty");

	return out;
}

/// Per-cell conversion inside a range. The Cell*ToDefault flags say an unusable
/// cell becomes the type's default rather than an error, which is how a sparse
/// range is read.
template <class T, class X>
T read_cell(const X& o, const char* name, unsigned conv)
{
	T out = T();
	if (is_absent(o)) {
		// Reason: see the note in extent(). Excel gives one empty inside a
		// range, so both the Empty and the Blank permission are honoured by it.
		if ((conv & (Conv::CellBlankToDefault | Conv::CellEmptyToDefault)) != 0)
			return out;
		reject(name, "contains an empty cell");
	}
	if (!Scalar<X, T>::read(o, out)) {
		if ((conv & Conv::CellEmptyToDefault) != 0)
			return T();
		reject(name, Scalar<X, T>::wanted());
	}
	if ((conv & Conv::CellZeroToDefault) != 0 && is_zero(out))
		return T();
	return out;
}

// ---------------------------------------------------------------------------
// the handle table
// ---------------------------------------------------------------------------

/// Handles, keyed by the text that appears in the cell.
///
/// The spelling matches the portable backend's (`NxMatrixPtr:1`) so that a
/// message, a test and a cell all say the same thing. See the header comment
/// for why this is text rather than a HANDLEX, and nx_handle_table.h for the
/// rules, which are tested there without Excel.
class Handles {
public:
	static HandleTable& Instance()
	{
		static HandleTable h;
		return h;
	}
};

// ---------------------------------------------------------------------------
// the calling cell
// ---------------------------------------------------------------------------

/// Who called, and what that cell shows before this call's result lands.
struct Caller {
	/// "sheet-id:row1:col1:row2:col2" (see owner_text), or empty when the call
	/// did not come from a worksheet cell (VBA, Evaluate) or Excel would not say.
	std::string owner;
	/// Every text in the calling cell(s) right now.
	std::vector<std::string> shown;
};

/// Free an XLOPER Excel allocated.
template <class X>
void excel_free(X& x)
{
	X* args[] = { &x };
	xll::traits<X>::Excelv(xlFree, nullptr, 1, args);
}

template <class X>
void collect_texts(const X& o, std::vector<std::string>& out)
{
	if (type_of(o) == xltypeStr) {
		out.push_back(str_of(o));
	}
	else if (type_of(o) == xltypeMulti) {
		const unsigned n = multi_rows(o) * multi_cols(o);
		for (unsigned i = 0; i < n; ++i)
			if (type_of(o.val.array.lparray[i]) == xltypeStr)
				out.push_back(str_of(o.val.array.lparray[i]));
	}
}

/// The owner of a handle: the sheet's id and the calling rectangle.
///
/// Reason: an id rather than the sheet's name. It survives a rename, and it is
/// what sweep_after_calculation() needs to build a reference back to the cell.
template <class R>
std::string owner_text(unsigned long long sheet_id, const R& r)
{
	return std::to_string(sheet_id) + ":" + std::to_string(r.rwFirst) + ":"
		   + std::to_string(r.colFirst) + ":" + std::to_string(r.rwLast) + ":"
		   + std::to_string(r.colLast);
}

/// The sheet id behind a sheet name, or 0.
template <class X>
unsigned long long sheet_id_of(X& sheet_name)
{
	X ref{};
	X* args[] = { &sheet_name };
	if (xll::traits<X>::Excelv(xlSheetId, &ref, 1, args) != xlretSuccess)
		return 0;
	const unsigned long long id =
		type_of(ref) == xltypeRef ? static_cast<unsigned long long>(ref.val.mref.idSheet) : 0;
	excel_free(ref);
	return id;
}

/// Ask Excel which cell is calling and what it shows.
///
/// Reason: this is how a recalculated creator frees the object it replaces
/// (see HandleTable::EvictShown). xlfCaller for the cell, xlSheetNm and
/// xlSheetId for its sheet, xlCoerce for what it shows. Any refusal leaves the
/// owner empty, and an empty owner frees nothing -- the handle then lives
/// until a flush, as every handle did before.
///
/// ONLY CALL THIS FROM A FUNCTION REGISTERED WITH '#'. Measured in Excel:
/// from an ordinary function xlCoerce on the calling cell returns
/// xlretUncalced, and Excel then throws the function's result away -- the cell
/// shows 0. Registered '#' (every handle creator, see xllgen's abi.py), the
/// same call returns the key the cell showed before this calculation. It also
/// showed xlfCaller answering xltypeSRef, which carries no sheet, hence
/// xlSheetNm; xltypeRef is handled too in case another Excel answers that.
template <class X>
Caller read_caller()
{
	Caller out;

	X caller{};
	if (xll::traits<X>::Excelv(xlfCaller, &caller, 0, nullptr) != xlretSuccess)
		return out;

	// Reason: Excel answered xltypeSRef in every measured case, which names
	// a rectangle but not its sheet; xlSheetNm then xlSheetId recover it.
	// xltypeRef carries the id itself and is taken directly.
	const XLREF12* r12 = nullptr;
	const XLREF* r4 = nullptr;
	unsigned long long sheet = 0;
	if constexpr (std::is_same_v<X, XLOPER12>) {
		if (type_of(caller) == xltypeSRef)
			r12 = &caller.val.sref.ref;
		else if (type_of(caller) == xltypeRef && caller.val.mref.lpmref != nullptr
				 && caller.val.mref.lpmref->count >= 1) {
			r12 = &caller.val.mref.lpmref->reftbl[0];
			sheet = static_cast<unsigned long long>(caller.val.mref.idSheet);
		}
	}
	else {
		if (type_of(caller) == xltypeSRef)
			r4 = &caller.val.sref.ref;
		else if (type_of(caller) == xltypeRef && caller.val.mref.lpmref != nullptr
				 && caller.val.mref.lpmref->count >= 1) {
			r4 = &caller.val.mref.lpmref->reftbl[0];
			sheet = static_cast<unsigned long long>(caller.val.mref.idSheet);
		}
	}

	if (r12 != nullptr || r4 != nullptr) {
		X* args[] = { &caller };

		// Reason: the sheet is part of the owner. Two cells at the same
		// address on different sheets must not share one, or one could free
		// the other's object.
		if (sheet == 0) {
			X name{};
			if (xll::traits<X>::Excelv(xlSheetNm, &name, 1, args) == xlretSuccess) {
				if (type_of(name) == xltypeStr)
					sheet = sheet_id_of(name);
				excel_free(name);
			}
		}

		X value{};
		if (sheet != 0 && xll::traits<X>::Excelv(xlCoerce, &value, 1, args) == xlretSuccess) {
			collect_texts(value, out.shown);
			out.owner = r12 != nullptr ? owner_text(sheet, *r12) : owner_text(sheet, *r4);
			excel_free(value);
		}
	}

	excel_free(caller);
	return out;
}

/// Whether a result registers at least one handle.
inline bool has_handle(const Value& v)
{
	if (v.kind() == Value::Kind::Handle)
		return true;
	if (v.kind() == Value::Kind::Grid)
		for (std::size_t r = 0; r < v.rows(); ++r)
			for (std::size_t c = 0; c < v.cols(); ++c)
				if (has_handle(v.cell(r, c)))
					return true;
	return false;
}

/// What the cell(s) an owner names show now, as text.
///
/// Runs in the calculation-ended command, where reading any cell is allowed.
/// nullopt when the owner does not parse or Excel will not read the cell --
/// its sheet deleted, its workbook closed -- and the sweep then keeps the
/// handle rather than guess.
inline std::optional<std::vector<std::string>> shown_at(const std::string& owner)
{
	unsigned long long sheet = 0;
	long long r1 = 0, c1 = 0, r2 = 0, c2 = 0;
	if (std::sscanf(owner.c_str(), "%llu:%lld:%lld:%lld:%lld", &sheet, &r1, &c1, &r2, &c2) != 5)
		return std::nullopt;

	XLMREF12 area{};
	area.count = 1;
	area.reftbl[0].rwFirst = static_cast<RW>(r1);
	area.reftbl[0].colFirst = static_cast<COL>(c1);
	area.reftbl[0].rwLast = static_cast<RW>(r2);
	area.reftbl[0].colLast = static_cast<COL>(c2);

	XLOPER12 ref{};
	ref.xltype = xltypeRef;
	ref.val.mref.idSheet = static_cast<IDSHEET>(sheet);
	ref.val.mref.lpmref = &area;

	XLOPER12 value{};
	LPXLOPER12 args[] = { &ref };
	if (::Excel12v(xlCoerce, &value, 1, args) != xlretSuccess)
		return std::nullopt;

	std::vector<std::string> out;
	collect_texts(value, out);
	excel_free(value);
	return out;
}

template <class X, class T>
bool Scalar<X, NxHandle<T>>::read(const X& o, NxHandle<T>& out)
{
	if (type_of(o) != xltypeStr)
		return false;

	const std::string key = str_of(o);
	const std::shared_ptr<void>* found =
		Handles::Instance().Find(key, HandleTraits<T>::name);
	if (found == nullptr)
		return false;

	out.ptr = std::static_pointer_cast<T>(*found);
	if (const std::string* info = Handles::Instance().Info(key))
		out.info = *info;
	return true;
}

// ---------------------------------------------------------------------------
// building a result
// ---------------------------------------------------------------------------

template <class X>
xll::XOPER<X> make_text(const std::string& utf8)
{
	if constexpr (std::is_same_v<X, XLOPER12>) {
		const std::wstring w = to_wide(utf8);
		return xll::XOPER<X>(w.c_str(), static_cast<int>(w.size()));
	}
	else {
		return xll::XOPER<X>(utf8.c_str(), static_cast<int>(utf8.size()));
	}
}

template <class X>
xll::XOPER<X> to_oper(const Value& v, const std::string& owner);

/// A vector laid out the way the model's ResultInRow / ResFormat argument says.
///
/// Reason: this is not formatting. 28 functions carry the orientation as a real
/// argument and the old bodies passed it to FromVector2, so a vector written the
/// wrong way round is a wrong answer that raises no error at all -- which is the
/// one failure a golden capture would not catch either.
template <class X, class F>
xll::XOPER<X> lay_out(std::size_t n, Value::Orient orient, F&& cell)
{
	const bool row = orient == Value::Orient::Row;
	xll::XOPER<X> out(row ? 1u : static_cast<unsigned>(n),
					  row ? static_cast<unsigned>(n) : 1u);
	for (std::size_t i = 0; i < n; ++i)
		out[static_cast<unsigned>(i)] = cell(i);
	return out;
}

/// `owner` is recorded against any handle the value registers; see Caller.
template <class X>
xll::XOPER<X> to_oper(const Value& v, const std::string& owner)
{
	switch (v.kind()) {
	case Value::Kind::Nil:
		return xll::XOPER<X>();

	case Value::Kind::Boolean:
		return xll::XOPER<X>(v.boolean());

	case Value::Kind::Integer:
		// Reason: returned as a number rather than xltypeInt. Excel's own
		// arithmetic is double throughout, and an xltypeInt result is coerced to
		// one the moment it is used; going straight there keeps one
		// representation rather than two that must agree.
		return xll::XOPER<X>(static_cast<double>(v.integer()));

	case Value::Kind::Number:
		return xll::XOPER<X>(v.number());

	case Value::Kind::Text:
		return make_text<X>(v.text());

	case Value::Kind::Numbers: {
		const std::vector<double>& xs = v.numbers();
		return lay_out<X>(xs.size(), v.orient(),
						  [&](std::size_t i) { return xll::XOPER<X>(xs[i]); });
	}

	case Value::Kind::Texts: {
		const std::vector<std::string>& xs = v.texts();
		return lay_out<X>(xs.size(), v.orient(),
						  [&](std::size_t i) { return make_text<X>(xs[i]); });
	}

	case Value::Kind::Table: {
		const Matrix<double>& m = v.table();
		xll::XOPER<X> out(static_cast<unsigned>(m.Rows()), static_cast<unsigned>(m.Cols()));
		for (std::size_t r = 0; r < m.Rows(); ++r)
			for (std::size_t c = 0; c < m.Cols(); ++c)
				out(static_cast<unsigned>(r), static_cast<unsigned>(c)) =
					xll::XOPER<X>(m(r, c));
		return out;
	}

	case Value::Kind::Grid: {
		xll::XOPER<X> out(static_cast<unsigned>(v.rows()), static_cast<unsigned>(v.cols()));
		for (std::size_t r = 0; r < v.rows(); ++r)
			for (std::size_t c = 0; c < v.cols(); ++c)
				out(static_cast<unsigned>(r), static_cast<unsigned>(c)) =
					to_oper<X>(v.cell(r, c), owner);
		return out;
	}

	case Value::Kind::Handle:
		// Registering the payload is the backend's job, not the body's: a body
		// returns a Value holding the handle, and this is where that becomes
		// something a sheet can hold and hand back. All 72 HandleCreator
		// functions arrive here.
		return make_text<X>(Handles::Instance().Add(v.handle_type(), v.handle_ptr(),
													v.handle_info(), owner));
	}

	return xll::XOPER<X>();
}

/// Where a returned value lives until Excel has copied it.
///
/// Reason: an add-in returning a pointer must hand Excel memory that outlives
/// the return, and xll::XOPER owns and frees its own. One slot per (thread, ABI)
/// is reused, so the previous result is freed when the next one is assigned.
///
/// thread_local rather than static because Excel may call a thread-safe function
/// on any of its calculation threads. None of NitroX's 160 is registered
/// thread-safe -- the library's curve caches are filled lazily without
/// synchronisation, so none can be until that changes -- so this
/// is belt and braces, but it is the cheap kind.
template <class X>
xll::XOPER<X>& result_slot()
{
	static thread_local xll::XOPER<X> slot;
	return slot;
}

// ---------------------------------------------------------------------------
// host_info
// ---------------------------------------------------------------------------

/// This DLL's own path.
///
/// Reason: taken from the address of a function in this module rather than from
/// GetModuleHandle(nullptr), which would answer EXCEL.EXE. xll's dllmain.cpp has
/// the HINSTANCE but keeps it commented out upstream, and this avoids editing
/// the vendored copy for it.
std::wstring module_path()
{
	HMODULE self = nullptr;
	if (!::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
								  | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
							  reinterpret_cast<LPCWSTR>(&module_path), &self))
		return std::wstring();

	wchar_t buf[MAX_PATH] = { 0 };
	const DWORD n = ::GetModuleFileNameW(self, buf, MAX_PATH);
	return std::wstring(buf, n);
}

/// One string from this DLL's version resource.
std::string version_string(const wchar_t* field)
{
	const std::wstring path = module_path();
	if (path.empty())
		return std::string();

	DWORD ignored = 0;
	const DWORD size = ::GetFileVersionInfoSizeW(path.c_str(), &ignored);
	if (size == 0)
		return std::string();

	std::vector<unsigned char> block(size);
	if (!::GetFileVersionInfoW(path.c_str(), 0, size, block.data()))
		return std::string();

	// The translation table says which language/codepage the strings are under.
	struct LangCp { WORD lang; WORD cp; };
	LangCp* trans = nullptr;
	UINT trans_bytes = 0;
	if (!::VerQueryValueW(block.data(), L"\\VarFileInfo\\Translation",
						  reinterpret_cast<LPVOID*>(&trans), &trans_bytes)
		|| trans == nullptr || trans_bytes < sizeof(LangCp))
		return std::string();

	wchar_t query[128];
	std::swprintf(query, 128, L"\\StringFileInfo\\%04x%04x\\%s", trans[0].lang,
				  trans[0].cp, field);

	wchar_t* value = nullptr;
	UINT value_len = 0;
	if (!::VerQueryValueW(block.data(), query, reinterpret_cast<LPVOID*>(&value),
						  &value_len)
		|| value == nullptr)
		return std::string();

	return from_wide(value, value_len == 0 ? 0 : value_len - 1);
}

// ---------------------------------------------------------------------------
// the Function Wizard
// ---------------------------------------------------------------------------

struct WizardSearch {
	DWORD thread = 0;
	bool found = false;
};

BOOL CALLBACK wizard_probe(HWND hwnd, LPARAM param)
{
	auto* search = reinterpret_cast<WizardSearch*>(param);

	// The Function Wizard and the Insert Function dialog are both windows of a
	// class beginning "bosa_sdm_xl", followed by a version-specific suffix --
	// which is why this is a prefix test and not an equality test. Documented
	// by Microsoft and stable since Excel 97.
	wchar_t cls[64] = { 0 };
	if (::GetClassNameW(hwnd, cls, 64) == 0)
		return TRUE;

	if (::wcsncmp(cls, L"bosa_sdm_xl", 11) != 0)
		return TRUE;

	// Reason: visibility matters. Excel keeps the window around after the
	// wizard closes, so a class-name match alone reports "in the wizard"
	// forever after the user has opened it once -- which would make 150
	// functions return #N/A for the rest of the session.
	if (!::IsWindowVisible(hwnd))
		return TRUE;

	search->found = true;
	return FALSE;  // stop enumerating
}

}  // namespace xllbe

// ---------------------------------------------------------------------------
// the nx_host.h contract
// ---------------------------------------------------------------------------

bool in_formula_wizard()
{
	// Reason: enumerated on Excel's own UI thread rather than over every window
	// on the desktop. A second Excel instance showing its wizard must not make
	// this one hide its results, and EnumWindows would not tell them apart.
	//
	// This is the technique Microsoft documents for the XLL SDK, written from
	// that description. xlOil's Caller.cpp solves the same problem, but none of
	// it is copied here (copying would bring its attribution conditions).
	xllbe::WizardSearch search;
	search.thread = ::GetCurrentThreadId();
	::EnumThreadWindows(search.thread, xllbe::wizard_probe,
						reinterpret_cast<LPARAM>(&search));
	return search.found;
}

void clear_handles()
{
	xllbe::Handles::Instance().Clear();
}

std::size_t handle_count()
{
	return xllbe::Handles::Instance().Count();
}

std::size_t sweep_after_calculation()
{
	return xllbe::Handles::Instance().SweepPending(xllbe::shown_at);
}

std::string host_info(const char* key)
{
	if (key == nullptr)
		return std::string();

	const std::string k(key);
	if (k == "FileVersion")
		return xllbe::version_string(L"FileVersion");
	if (k == "CompanyName")
		return xllbe::version_string(L"CompanyName");
	if (k == "FileName") {
		const std::wstring path = xllbe::module_path();
		const std::size_t slash = path.find_last_of(L"\\/");
		const std::wstring name =
			slash == std::wstring::npos ? path : path.substr(slash + 1);
		return xllbe::from_wide(name.c_str(), name.size());
	}

	// Reason: an unknown key is an empty string, not a throw. NitroX_VersionInfo
	// is a diagnostic function, and a diagnostic should not be the thing that
	// breaks.
	return std::string();
}

// ---------------------------------------------------------------------------
// In
// ---------------------------------------------------------------------------

template <class Abi>
std::string In<Abi>::text(typename Abi::Text raw) const
{
	if constexpr (std::is_same_v<typename Abi::Text, const wchar_t*>)
		return raw ? xllbe::from_wide(raw, ::wcslen(raw)) : std::string();
	else
		return raw ? std::string(raw) : std::string();
}

template <class Abi>
template <class T>
T In<Abi>::scalar(typename Abi::Oper op, const char* name, unsigned conv, T dflt) const
{
	T out = T();
	return xllbe::read_scalar(xllbe::deref(op), name, conv, out) ? out : dflt;
}

template <class Abi>
template <class T>
std::optional<T> In<Abi>::opt_scalar(typename Abi::Oper op, const char* name,
									 unsigned conv) const
{
	T out = T();
	if (!xllbe::read_scalar(xllbe::deref(op), name, conv, out))
		return std::nullopt;
	return out;
}

template <class Abi>
template <class T>
std::vector<T> In<Abi>::vector(typename Abi::Oper op, const char* name, unsigned conv) const
{
	using X = xllbe::OperOf<Abi>;

	const X& o = xllbe::deref(op);
	std::vector<T> out;
	for (const X* cell : xllbe::extent(o, name, conv))
		out.push_back(xllbe::read_cell<T>(*cell, name, conv));
	return out;
}

template <class Abi>
template <class T>
Matrix<T> In<Abi>::matrix(typename Abi::Oper op, const char* name, unsigned conv) const
{
	using X = xllbe::OperOf<Abi>;

	const X& o = xllbe::deref(op);
	if (xllbe::type_of(o) != xltypeMulti) {
		if (xllbe::is_absent(o)) {
			if ((conv & Conv::RejectNullArray) != 0)
				xllbe::reject(name, "cannot be empty");
			return Matrix<T>();
		}
		Matrix<T> one(1, 1);
		one(0, 0) = xllbe::read_cell<T>(o, name, conv);
		return one;
	}

	const unsigned rows = xllbe::multi_rows(o);
	const unsigned cols = xllbe::multi_cols(o);
	Matrix<T> out(rows, cols);
	for (unsigned r = 0; r < rows; ++r)
		for (unsigned c = 0; c < cols; ++c)
			out(r, c) = xllbe::read_cell<T>(xllbe::multi_at(o, r, c), name, conv);
	return out;
}

template <class Abi>
template <class T>
NxHandle<T> In<Abi>::handle(typename Abi::Text raw, const char* type) const
{
	const std::string key = text(raw);
	const std::shared_ptr<void>* found = xllbe::Handles::Instance().Find(key, type);
	if (found == nullptr)
		throw std::runtime_error("Error : '" + key + "' is not a live " + type + ".");

	NxHandle<T> out;
	out.ptr = std::static_pointer_cast<T>(*found);
	if (const std::string* info = xllbe::Handles::Instance().Info(key))
		out.info = *info;
	return out;
}

template <class Abi>
template <class T>
const NxHandle<T>* In<Abi>::opt_handle(typename Abi::Oper op, const char* type) const
{
	// Reason: the caller gets a pointer, so the handle has to outlive this
	// call. There is one slot per (Abi, T), not per argument: a function with
	// two optional handles of the same T would see the second overwrite the
	// first. None does, and xllgen's emitter refuses to generate one.
	static thread_local NxHandle<T> slot;

	using X = xllbe::OperOf<Abi>;
	const X& o = xllbe::deref(op);
	if (xllbe::is_absent(o) || xllbe::type_of(o) != xltypeStr)
		return nullptr;

	const std::string key = xllbe::str_of(o);
	const std::shared_ptr<void>* found = xllbe::Handles::Instance().Find(key, type);
	if (found == nullptr)
		return nullptr;

	slot = NxHandle<T>();
	slot.ptr = std::static_pointer_cast<T>(*found);
	if (const std::string* info = xllbe::Handles::Instance().Info(key))
		slot.info = *info;
	return &slot;
}

template <class Abi>
template <class T>
bool In<Abi>::try_handle(typename Abi::Oper op, NxHandle<T>& out, const char* type) const
{
	using X = xllbe::OperOf<Abi>;

	const X& o = xllbe::deref(op);
	if (xllbe::type_of(o) != xltypeStr)
		return false;

	const std::string key = xllbe::str_of(o);
	const std::shared_ptr<void>* found = xllbe::Handles::Instance().Find(key, type);
	if (found == nullptr)
		return false;

	out.ptr = std::static_pointer_cast<T>(*found);
	if (const std::string* info = xllbe::Handles::Instance().Info(key))
		out.info = *info;
	return true;
}

template <class Abi>
template <class T>
bool In<Abi>::try_scalar(typename Abi::Oper op, T& out, unsigned conv, T dflt) const
{
	// The branch's own rules decide, as XLL+ ran each branch under its own
	// CScalarConvertParams; a refusal means "not this branch", never an error.
	T v = T();
	const char* why = nullptr;
	switch (xllbe::scalar_rules<xllbe::OperOf<Abi>, T>(xllbe::deref(op), conv, v, why)) {
	case xllbe::Rule::Value:
		out = std::move(v);
		return true;
	case xllbe::Rule::Default:
		out = std::move(dflt);
		return true;
	case xllbe::Rule::Refused:
		break;
	}
	return false;
}

template <class Abi>
template <class T>
bool In<Abi>::try_vector(typename Abi::Oper op, std::vector<T>& out) const
{
	using X = xllbe::OperOf<Abi>;

	const X& o = xllbe::deref(op);
	if (xllbe::type_of(o) != xltypeMulti)
		return false;

	out.clear();
	const unsigned n = xllbe::multi_rows(o) * xllbe::multi_cols(o);
	for (unsigned i = 0; i < n; ++i) {
		T v = T();
		if (!xllbe::Scalar<X, T>::read(o.val.array.lparray[i], v))
			return false;
		out.push_back(v);
	}
	return true;
}

template <class Abi>
bool In<Abi>::try_text(typename Abi::Oper op, std::string& out, unsigned conv,
					   const std::string& dflt) const
{
	return try_scalar<std::string>(op, out, conv, dflt);
}

// ---------------------------------------------------------------------------
// Out
// ---------------------------------------------------------------------------

template <class Abi>
Out<Abi>& Out<Abi>::operator=(const Value& v)
{
	mValue = v;
	mFailed = false;
	mError.clear();
	return *this;
}

template <class Abi>
typename Abi::Ret Out<Abi>::release()
{
	using X = xllbe::OperOf<Abi>;
	xll::XOPER<X>& slot = xllbe::result_slot<X>();

	// Reason: the cell's previous handle goes before the new one is made.
	// Only a successful result carrying a handle asks, because only a creator
	// is registered '#' and read_caller() is unsafe anywhere else (see there).
	// The cost: a creator that starts failing leaves its last object in the
	// table, since a failure cannot tell a creator from any other function.
	std::string owner;
	if (!mFailed && xllbe::has_handle(mValue)) {
		xllbe::Caller caller = xllbe::read_caller<X>();
		xllbe::Handles::Instance().EvictShown(caller.shown, caller.owner);
		owner = std::move(caller.owner);
	}

	if (mFailed) {
		// Reason: the message goes into the cell as text, rather than #VALUE!.
		// Every message this library raises is written to be read by whoever
		// typed the formula -- "Error : argument Freq is not a number." -- and
		// the ~1,500 checks in tests/ assert on their content. An error code
		// would throw all of that away at the last step.
		slot = xllbe::make_text<X>(mError);
	}
	else {
		slot = xllbe::to_oper<X>(mValue, owner);
	}

	return &slot;
}

template <class Abi>
typename Abi::Ret Out<Abi>::not_available()
{
	using X = xllbe::OperOf<Abi>;
	xll::XOPER<X>& slot = xllbe::result_slot<X>();
	slot = xll::XOPER<X>(xll::XOPER<X>::Err::NA);
	return &slot;
}

template <class Abi>
void Out<Abi>::fail(const std::string& message)
{
	mFailed = true;
	mError = message;
	mValue = Value();
}

}  // namespace nx

// ---------------------------------------------------------------------------
// Explicit instantiations.
//
// nx_host.h is declarations only, so every (Abi, T) pair the adapters use has to
// be instantiated here. The lists come from the generator, which derives them by
// reading back the adapters it produced in the same run. That is what makes this
// file fail to LINK rather than silently miss a case when the model grows a new
// argument shape -- the one property that makes two backends safe to maintain.

#include "nx_instantiations.gen.h"

#define NX_ABI Abi4
#include "nx_instantiate_in.inc"
#undef NX_ABI

#define NX_ABI Abi12
#include "nx_instantiate_in.inc"
#undef NX_ABI
