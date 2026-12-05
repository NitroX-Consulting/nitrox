#ifndef __NX_HOST_H__
#define __NX_HOST_H__

// The contract between the generated Excel layer and whatever hosts it.
//
// This file is NOT generated. It is the whole of what a backend has to
// supply: the 160 generated adapters in generated/ speak only what is
// declared here, so changing backend means writing one implementation of
// this header rather than touching the generated code. The surface is
// In<Abi> with eleven members, Out<Abi> with four, in_formula_wizard() and
// current_error() -- measured against the emitted files, not estimated.
//
// xll was proved on MSVC and vendored at 481178b, so it is the backend;
// xlOil was the fallback that turned out not to be needed.
//
// It also means the generated layer can be exercised without Excel, by
// implementing these against a plain in-process test double. That is the
// only way to test the wrapper layer at all on a machine with no Excel.
//
// Declarations only. Each backend provides the definitions.

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// A backend building against Excel defines NX_HAS_EXCEL and supplies the real
// XLOPER types.
//
// Reason: included here, at global scope, rather than at the point below where
// the two ABIs are declared. It has to pull in <Windows.h> and XLCALL.H, and
// those declare thousands of names that belong in the global namespace; an
// include from inside `namespace nx` would nest every one of them in nx. The
// header opens `namespace nx` itself for the three types it adds.
#if defined(NX_HAS_EXCEL)
#include "nx_abi_excel.h"
#endif

#if defined(_WIN32)
#define NX_XLL_EXPORT __declspec(dllexport)
#else
#define NX_XLL_EXPORT
#endif

namespace nx {

// --------------------------------------------------------------------------
// values crossing the boundary

/// One handle. Replaces the 43 near-identical bridge classes of
/// NX_PtrBridgeForXllPlus.h, which were this exact pair of members
/// (`boostPtr` and `info`) written out 43 times.
template <class T>
struct NxHandle {
	std::shared_ptr<T> ptr;
	std::string info;

	explicit operator bool() const { return static_cast<bool>(ptr); }
	T* operator->() const { return ptr.get(); }
	T& operator*() const { return *ptr; }
};

/// A rectangular range. Four arguments in the model are rank 2.
template <class T>
class Matrix {
public:
	Matrix() = default;
	Matrix(std::size_t rows, std::size_t cols)
		: mRows(rows), mCols(cols), mCells(rows * cols) {}

	std::size_t Rows() const { return mRows; }
	std::size_t Cols() const { return mCols; }
	const T& operator()(std::size_t r, std::size_t c) const { return mCells[r * mCols + c]; }
	T& operator()(std::size_t r, std::size_t c) { return mCells[r * mCols + c]; }

private:
	std::size_t mRows = 0;
	std::size_t mCols = 0;
	std::vector<T> mCells;
};

/// Identifies a handle's type without needing that type to be complete.
///
/// `nx_handles.gen.h` only forward-declares the 43 payload classes, so
/// nothing that requires a complete `T` -- `typeid`, a deleter, `sizeof` --
/// can be written there. The generator emits one specialisation per handle
/// type instead, so the identity travels as the name the model already uses
/// (`NxSwapPtr`), which is also what a handle looks like in a cell today.
template <class T>
struct HandleTraits;  // specialised per handle type in nx_handles.gen.h

/// What a ported body returns: a scalar, a string, a vector, a table, a
/// mixed grid or a handle, which is everything the current _Impl bodies put
/// into a CXlOper.
///
/// A backend has to read this back out to build an XLOPER, so the shape is
/// public: `kind()` says which arm is live and the matching accessor returns
/// it. Asking for the wrong arm throws rather than returning a default,
/// because a silently empty cell is the kind of bug that survives a golden
/// capture.
class Value {
public:
	enum class Kind {
		Nil,       ///< an empty cell
		Boolean,
		Integer,
		Number,
		Text,
		Numbers,   ///< std::vector<double>, laid out per orient()
		Texts,     ///< std::vector<std::string>, laid out per orient()
		Table,     ///< Matrix<double>
		Grid,      ///< a rectangle of Values, for a report that mixes types
		Handle,
	};

	/// Which way a vector is written into the sheet. The model carries this
	/// as a per-function argument (`ResultInRow`, `ResFormat`), and the
	/// bodies pass it to FromVector2 today, so it is observable behaviour
	/// and not a formatting detail.
	enum class Orient { Row, Column };

	Value();
	Value(bool v);
	Value(long v);
	Value(double v);
	Value(std::string v);
	Value(std::vector<double> v, Orient orient = Orient::Row);
	Value(std::vector<std::string> v, Orient orient = Orient::Row);
	Value(Matrix<double> v);

	/// A rectangle that mixes types. `cells` is row-major and must hold
	/// exactly rows * cols entries.
	static Value grid(std::size_t rows, std::size_t cols, std::vector<Value> cells);

	/// The 72 HandleCreator functions return a freshly made handle. The
	/// `info` string is what appears in the cell alongside the type name.
	template <class T>
	Value(NxHandle<T> h);

	Kind kind() const;

	bool boolean() const;
	long integer() const;
	double number() const;
	const std::string& text() const;
	const std::vector<double>& numbers() const;
	const std::vector<std::string>& texts() const;
	const Matrix<double>& table() const;
	/// Meaningful for Numbers and Texts.
	Orient orient() const;

	std::size_t rows() const;
	std::size_t cols() const;
	const Value& cell(std::size_t r, std::size_t c) const;

	/// The model's name for the handle's type, e.g. "NxSwapPtr".
	const char* handle_type() const;
	/// The payload, type-erased. The control block still owns the real
	/// deleter, so the pointee is destroyed correctly without this header
	/// ever seeing a complete type.
	const std::shared_ptr<void>& handle_ptr() const;
	const std::string& handle_info() const;

	/// Only ever forward-declared here, so nothing outside nx_value.cpp can
	/// touch it. It is public purely so that file's own helpers can name it.
	struct Rep;

private:
	std::shared_ptr<Rep> mRep;

	/// Out-of-line so the template constructor above needs neither Rep nor
	/// a complete T.
	void set_handle(const char* type, std::shared_ptr<void> ptr, std::string info);

	/// Throws unless this Value holds `want`. `wanted` names it the way the
	/// message should read.
	void ensure(Kind want, const char* wanted) const;
};

template <class T>
Value::Value(NxHandle<T> h) {
	set_handle(HandleTraits<T>::name, std::shared_ptr<void>(std::move(h.ptr)),
			   std::move(h.info));
}

// --------------------------------------------------------------------------
// conversion flags
//
// These are XLL+'s per-argument conversion rules, carried across unchanged
// because they are observable behaviour: whether a blank cell becomes the
// default, whether trailing empties are trimmed off a range, whether a null
// range is an error. The model records them per argument and the generated
// decode passes them through.

struct Conv {
	static constexpr unsigned None = 0;
	// scalars
	static constexpr unsigned BlankToDefault = 1u << 0;
	static constexpr unsigned ZeroToDefault = 1u << 1;
	static constexpr unsigned NonNumericToDefault = 1u << 2;
	// cells within a range
	static constexpr unsigned CellEmptyToDefault = 1u << 3;
	static constexpr unsigned CellBlankToDefault = 1u << 4;
	static constexpr unsigned CellZeroToDefault = 1u << 5;
	// range extent
	static constexpr unsigned TruncateOnNil = 1u << 6;
	static constexpr unsigned TruncateOnBlank = 1u << 7;
	static constexpr unsigned TruncateOnZero = 1u << 8;
	static constexpr unsigned FillAll = 1u << 9;
	static constexpr unsigned FillUsedArea = 1u << 10;
	static constexpr unsigned RejectNullArray = 1u << 11;
	static constexpr unsigned VectorIsRow = 1u << 12;
	static constexpr unsigned VectorIsColumn = 1u << 13;
	// An omitted argument (not a blank cell) takes the default: XLL+'s
	// XLA_DEFAULT_EMPTY, which the model spells "Optional". Not a model flag
	// of its own -- the generator derives it, and only emits it where
	// BlankToDefault does not already cover an omitted argument.
	static constexpr unsigned MissingToDefault = 1u << 14;
};

// --------------------------------------------------------------------------
// errors

/// No branch of a choice group accepted the value the caller passed.
class ChoiceFailed {
public:
	explicit ChoiceFailed(const char* group) : mGroup(group) {}
	const std::string& Group() const { return mGroup; }

private:
	std::string mGroup;
};

/// The message for whatever is currently being handled, for the generated
/// catch-all. The library throws std::string at 88 sites, a few const char*,
/// and ALGLIB throws ap_error; this is the one place that has to know.
std::string current_error();

// --------------------------------------------------------------------------
// the two Excel ABIs

// Without NX_HAS_EXCEL the generated layer still compiles — which is what
// lets the 160 adapters be syntax-checked and unit-tested on a machine that
// has neither Excel nor the SDK. The Excel definitions of these three types
// come from nx_abi_excel.h, included at global scope near the top of this
// file for the reason given there.
#if !defined(NX_HAS_EXCEL)

/// The cell type the non-Excel backend passes around. Declared here and
/// defined by that backend.
///
/// Deliberately not `void*`: a `const char*` converts to a `void*` without
/// a word from the compiler, so an argument the model says is an oper could
/// be handed a string literal and read as a range. With a distinct pointer
/// type that is a compile error, which is what the real ABIs give us --
/// LPXLOPER is a real type too.
struct PortableCell;

/// Excel 4: char* strings, XLOPER.
struct Abi4 {
	using Text = const char*;
	using Oper = const PortableCell*;
	using Ret = void*;
};

/// Excel 12: XCHAR* strings, XLOPER12. The 64-bit one.
struct Abi12 {
	using Text = const wchar_t*;
	using Oper = const PortableCell*;
	using Ret = void*;
};

#endif

// --------------------------------------------------------------------------
// decoding

/// Reads arguments. `name` is the model's argument name and exists only so
/// that a rejection can say which argument it was, as XLL+ did.
template <class Abi>
class In {
public:
	std::string text(typename Abi::Text raw) const;

	template <class T>
	T scalar(typename Abi::Oper op, const char* name, unsigned conv, T dflt) const;

	template <class T>
	std::optional<T> opt_scalar(typename Abi::Oper op, const char* name, unsigned conv) const;

	template <class T>
	std::vector<T> vector(typename Abi::Oper op, const char* name, unsigned conv) const;

	template <class T>
	Matrix<T> matrix(typename Abi::Oper op, const char* name, unsigned conv) const;

	template <class T>
	NxHandle<T> handle(typename Abi::Text raw, const char* type) const;

	template <class T>
	const NxHandle<T>* opt_handle(typename Abi::Oper op, const char* type) const;

	// The choice-group probes. Each returns false rather than throwing, so
	// the generated code can try the branches in model order — the same
	// first-one-wins rule the XLL+ prologue used.
	//
	// try_scalar and try_text take the branch's own conversion flags and
	// default, as XLL+ gave each branch its own CScalarConvertParams: with
	// BlankToDefault a blank `Start` is the StartCode branch holding "",
	// which the body reads as spot. Without them (Conv::None) a branch
	// accepts only a value it can read.
	template <class T>
	bool try_handle(typename Abi::Oper op, NxHandle<T>& out, const char* type) const;

	template <class T>
	bool try_scalar(typename Abi::Oper op, T& out, unsigned conv, T dflt) const;

	template <class T>
	bool try_vector(typename Abi::Oper op, std::vector<T>& out) const;

	bool try_text(typename Abi::Oper op, std::string& out, unsigned conv,
				  const std::string& dflt) const;
};

/// Arguments that share a named bound must agree in length.
///
/// The model records this: two arguments that must be the same length carry
/// the same NamedBound, which XLL+ enforced before a body ever saw them. 17
/// functions rely on it, in groups of up to five, and the bodies do rely on
/// it -- nxPolyReg.Init walks X and indexes Y and W with the same subscript.
/// Without the check that is an out-of-bounds read reachable from a cell.
///
/// A rank-2 argument ties one dimension per bound, which is how
/// nxMatrix.Init pins M's rows to RowAxis and its columns to ColAxis.
void require_same_length(const char* bound,
						 std::initializer_list<std::pair<const char*, std::size_t>> args);

/// An argument the model gives a fixed extent. There is one:
/// nxStrip.BuildInflationIndex's SeasonalityCoefs, which is twelve monthly
/// coefficients and means nothing at any other length.
void require_exact_length(const char* argument, std::size_t actual, std::size_t expected);

/// Discard every live handle.
///
/// nxTools.FlushHandlesMemory exists so a user can reclaim the memory a
/// session has accumulated. The handle table belongs to the backend, so this
/// is the only place that can do it.
///
/// Note what changed in the port. The old wrapper called
/// psl::ClearHandleCache<T>() once per type from a hand-written list, and
/// that list reached 40 of the 43 handle types -- NxCdsCurvePtr,
/// NxCmsSpreadCapFloorPtr and NxInflaSabrPtr were never added to it, so a
/// "flush" left a bootstrapped credit curve in memory. The list cannot drift
/// again because there is no longer a list. Note that a
/// stale handle of one of those three types used to keep resolving after a
/// flush and now does not, which is the point of a flush but is visible.
void clear_handles();

/// How many handles the backend is holding. Diagnostic: NITROX.HANDLECOUNT
/// shows it in a cell, which is how a recalculation leak is seen at all.
std::size_t handle_count();

/// Something the host knows about itself.
///
/// Keys: "FileVersion", "CompanyName", "FileName". NitroX_VersionInfo is the
/// only caller, and under XLL+ it read them from the add-in's own version
/// resource through CXllApp -- which is exactly the sort of thing a backend
/// has and a ported body cannot reach. Returns an empty string for a key the
/// host cannot answer, rather than failing: a diagnostic function should not
/// be the thing that breaks.
std::string host_info(const char* key);

/// True while Excel is drawing the Function Wizard.
///
/// 150 of the 160 functions are marked HideInFormulaWizard, which is why
/// they show #N/A there today. `xll` has no equivalent; the check is the
/// bosa_sdm_xl* window class, and xlOil's Caller.cpp is a working
/// Apache-2.0 reference for it.
bool in_formula_wizard();

// --------------------------------------------------------------------------
// returning

template <class Abi>
class Out {
public:
	Out& operator=(const Value& v);

	/// Hand the result back to Excel.
	typename Abi::Ret release();

	/// #N/A, for the Function Wizard case.
	typename Abi::Ret not_available();

	/// Record an error for display. Never throws.
	void fail(const std::string& message);

private:
	// The storage is here rather than in each backend because a class has
	// one definition: a backend supplies the four members above, not extra
	// data. What it holds is backend-neutral -- a result, or the message
	// that replaced it -- and release() is where that becomes an XLOPER, or
	// whatever the backend's return type is.
	Value mValue;
	std::string mError;
	bool mFailed = false;
};

}  // namespace nx

/// The generated catch-all, one per export.
///
/// Every export gets one by construction, so no library throw can unwind out
/// of an extern "C" callback and into Excel. (52 of the 160 old hand-written
/// wrappers had no try at all, and none caught const char*, std::exception
/// or `...`.) Generating the handler means it cannot be forgotten on the
/// 161st function either.
#define NX_CATCH_ALL_TO(out)                    \
	catch (...) {                               \
		(out).fail(nx::current_error());        \
	}

#endif /* __NX_HOST_H__ */
