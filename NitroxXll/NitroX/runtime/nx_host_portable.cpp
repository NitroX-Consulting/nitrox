// The non-Excel backend. See nx_host_portable.h for why it exists.
//
// Two things here are worth knowing before changing anything.
//
// The conversion flags are not decoration. XLL+ applied them per argument and
// the model records them per argument, so they are observable behaviour:
// whether a blank cell becomes the default, whether trailing empties are
// trimmed off a range, whether an empty range is an error. They are
// implemented here rather than approximated, because a test that passes
// against an approximation tells the xll backend nothing.
//
// The explicit instantiations at the bottom come from
// nx_instantiations.gen.h, which the generator derives by reading back the
// adapters it produced. That is what makes this file fail to link rather than
// silently miss a case when the model grows a new argument shape.

#include "nx_host_portable.h"

#include <cmath>
#include <stdexcept>
#include <type_traits>
#include <string>
#include <utility>
#include <vector>

namespace nx {
namespace portable {
namespace {

bool gInFormulaWizard = false;

[[noreturn]] void reject(const char* name, const std::string& why)
{
	throw std::runtime_error(std::string("Error : argument ") + name + " " + why + ".");
}

const Oper& deref(const PortableCell* op)
{
	// Reason: a null Oper* means the adapter was handed nothing at all,
	// which is a caller bug rather than an omitted optional argument --
	// those arrive as Kind::Missing.
	if (op == nullptr)
		throw std::runtime_error("Error : a null argument reached the NitroX adapter.");
	return *op;
}

bool is_absent(const Oper& o)
{
	return o.kind == Oper::Kind::Missing || o.kind == Oper::Kind::Blank;
}

/// Narrow a wide string. wchar_t is 2 bytes on Windows and 4 elsewhere, and
/// both are handled; anything outside the BMP is not, because no argument in
/// the model is ever going to carry one.
std::string narrow(const wchar_t* s)
{
	std::string out;
	if (s == nullptr)
		return out;
	for (; *s; ++s)
	{
		const unsigned long c = static_cast<unsigned long>(*s);
		if (c < 0x80)
		{
			out.push_back(static_cast<char>(c));
		}
		else if (c < 0x800)
		{
			out.push_back(static_cast<char>(0xC0 | (c >> 6)));
			out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
		}
		else
		{
			out.push_back(static_cast<char>(0xE0 | (c >> 12)));
			out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
		}
	}
	return out;
}

// ---------------------------------------------------------------------------
// scalars

template <class T>
struct Scalar;

template <>
struct Scalar<double> {
	static bool read(const Oper& o, double& out)
	{
		if (o.kind == Oper::Kind::Number) { out = o.number; return true; }
		if (o.kind == Oper::Kind::Boolean) { out = o.boolean ? 1.0 : 0.0; return true; }
		return false;
	}
	static const char* wanted() { return "is not a number"; }
};

template <>
struct Scalar<long> {
	static bool read(const Oper& o, long& out)
	{
		double d = 0.0;
		if (!Scalar<double>::read(o, d))
			return false;
		out = static_cast<long>(d);
		return true;
	}
	static const char* wanted() { return "is not a number"; }
};

template <>
struct Scalar<bool> {
	static bool read(const Oper& o, bool& out)
	{
		if (o.kind == Oper::Kind::Boolean) { out = o.boolean; return true; }
		if (o.kind == Oper::Kind::Number) { out = o.number != 0.0; return true; }
		return false;
	}
	static const char* wanted() { return "is not a boolean"; }
};

template <>
struct Scalar<std::string> {
	static bool read(const Oper& o, std::string& out)
	{
		if (o.kind == Oper::Kind::Text) { out = o.text; return true; }
		return false;
	}
	static const char* wanted() { return "is not text"; }
};

/// Reads a handle cell.
///
/// Nine of the twelve vector element types the adapters use are handles, and
/// the generated call carries no type name for them -- `vector<NxHandle<T>>`
/// is all there is. The name comes from HandleTraits<T>, the same trait
/// nx::Value uses, which is why it lives in the contract rather than in the
/// generated adapter text.
template <class T>
struct Scalar<NxHandle<T>> {
	static bool read(const Oper& o, NxHandle<T>& out)
	{
		if (o.kind != Oper::Kind::Text)
			return false;
		const std::shared_ptr<void>* found =
			Handles::Instance().Find(o.text, HandleTraits<T>::name);
		if (found == nullptr)
			return false;
		out.ptr = std::static_pointer_cast<T>(*found);
		if (const std::string* info = Handles::Instance().Info(o.text))
			out.info = *info;
		return true;
	}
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
template <class T>
Rule scalar_rules(const Oper& o, unsigned conv, T& out, const char*& why)
{
	if (is_absent(o)) {
		// Reason: MissingToDefault is XLA_DEFAULT_EMPTY -- an omitted
		// argument, not a blank cell. BlankToDefault has always accepted
		// both here, so it is only consulted when BlankToDefault is off.
		if ((conv & Conv::BlankToDefault) != 0
			|| ((conv & Conv::MissingToDefault) != 0 && o.kind == Oper::Kind::Missing))
			return Rule::Default;
		why = "is required but was not supplied";
		return Rule::Refused;
	}

	if (!Scalar<T>::read(o, out)) {
		if ((conv & Conv::NonNumericToDefault) != 0)
			return Rule::Default;
		why = Scalar<T>::wanted();
		return Rule::Refused;
	}

	if ((conv & Conv::ZeroToDefault) != 0 && is_zero(out))
		return Rule::Default;

	return Rule::Value;
}

/// scalar_rules() for an argument that must be usable: false means "take the
/// default", and a refusal is an error naming the argument.
template <class T>
bool read_scalar(const Oper& o, const char* name, unsigned conv, T& out)
{
	const char* why = nullptr;
	switch (scalar_rules<T>(o, conv, out, why)) {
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

/// The cells of a range, in reading order, after the extent rules.
///
/// A single cell is a one-element range: Excel lets a scalar stand in for a
/// range, and several functions are called that way.
std::vector<const Oper*> extent(const Oper& o, const char* name, unsigned conv)
{
	std::vector<const Oper*> out;
	if (o.kind == Oper::Kind::Array)
	{
		out.reserve(o.cells.size());
		for (const Oper& c : o.cells)
			out.push_back(&c);
	}
	else if (!is_absent(o))
	{
		out.push_back(&o);
	}

	if ((conv & Conv::VectorIsRow) != 0 && o.kind == Oper::Kind::Array && o.rows > 1)
		reject(name, "must be a single row");
	if ((conv & Conv::VectorIsColumn) != 0 && o.kind == Oper::Kind::Array && o.cols > 1)
		reject(name, "must be a single column");

	// Trailing cells are dropped before anything is converted, which is what
	// makes a range selected generously -- a whole column, say -- usable.
	const bool onNil = (conv & Conv::TruncateOnNil) != 0;
	const bool onBlank = (conv & Conv::TruncateOnBlank) != 0;
	const bool onZero = (conv & Conv::TruncateOnZero) != 0;
	if (onNil || onBlank || onZero)
	{
		while (!out.empty())
		{
			const Oper& last = *out.back();
			const bool nil = last.kind == Oper::Kind::Missing;
			const bool blank = last.kind == Oper::Kind::Blank;
			const bool zero = (last.kind == Oper::Kind::Number && last.number == 0.0)
						   || (last.kind == Oper::Kind::Text && last.text.empty());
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

/// Per-cell conversion inside a range. The Cell*ToDefault flags say an
/// unusable cell becomes the type's default rather than an error, which is
/// how a sparse range is read.
template <class T>
T read_cell(const Oper& o, const char* name, unsigned conv)
{
	T out = T();
	if (is_absent(o))
	{
		const unsigned allow = o.kind == Oper::Kind::Blank ? Conv::CellBlankToDefault
														   : Conv::CellEmptyToDefault;
		if ((conv & allow) != 0)
			return out;
		reject(name, "contains an empty cell");
	}
	if (!Scalar<T>::read(o, out))
	{
		if ((conv & Conv::CellEmptyToDefault) != 0)
			return T();
		reject(name, Scalar<T>::wanted());
	}
	if ((conv & Conv::CellZeroToDefault) != 0 && is_zero(out))
		return T();
	return out;
}

}  // namespace

// ---------------------------------------------------------------------------
// Oper

}  // namespace portable

PortableCell PortableCell::Missing() { return PortableCell(); }

PortableCell PortableCell::Blank()
{
	PortableCell o;
	o.kind = Kind::Blank;
	return o;
}

PortableCell PortableCell::Num(double v)
{
	PortableCell o;
	o.kind = Kind::Number;
	o.number = v;
	return o;
}

PortableCell PortableCell::Bool(bool v)
{
	PortableCell o;
	o.kind = Kind::Boolean;
	o.boolean = v;
	return o;
}

PortableCell PortableCell::Str(std::string v)
{
	PortableCell o;
	o.kind = Kind::Text;
	o.text = std::move(v);
	return o;
}

namespace {

template <class T>
PortableCell make_range(const std::vector<T>& v, bool asRow)
{
	std::vector<PortableCell> cells;
	cells.reserve(v.size());
	for (const T& x : v)
	{
		if constexpr (std::is_same_v<T, double>)
			cells.push_back(PortableCell::Num(x));
		else
			cells.push_back(PortableCell::Str(x));
	}
	return asRow ? PortableCell::Grid(1, v.size(), std::move(cells))
				 : PortableCell::Grid(v.size(), 1, std::move(cells));
}

}  // namespace

PortableCell PortableCell::Row(std::vector<double> v) { return make_range(v, true); }
PortableCell PortableCell::Row(std::vector<std::string> v) { return make_range(v, true); }
PortableCell PortableCell::Col(std::vector<double> v) { return make_range(v, false); }
PortableCell PortableCell::Col(std::vector<std::string> v) { return make_range(v, false); }

PortableCell PortableCell::Grid(std::size_t rows, std::size_t cols, std::vector<PortableCell> cells)
{
	if (cells.size() != rows * cols)
		throw std::runtime_error("Error : a range of " + std::to_string(rows) + " by "
								 + std::to_string(cols) + " needs "
								 + std::to_string(rows * cols) + " cells.");
	PortableCell o;
	o.kind = Kind::Array;
	o.rows = rows;
	o.cols = cols;
	o.cells = std::move(cells);
	return o;
}

const PortableCell& PortableCell::at(std::size_t r, std::size_t c) const
{
	if (kind != Kind::Array || r >= rows || c >= cols)
		throw std::runtime_error("Error : cell (" + std::to_string(r) + ", "
								 + std::to_string(c) + ") is outside this range.");
	return cells[r * cols + c];
}

// ---------------------------------------------------------------------------
// Handles

namespace portable {

Handles& Handles::Instance()
{
	static Handles h;
	return h;
}

std::string Handles::Add(const char* type, std::shared_ptr<void> ptr, std::string info)
{
	// Reason: a handle with no payload is a landmine. The decode finds it by
	// name, hands the body a handle that looks live, and the body
	// dereferences it -- which is a segfault rather than an error, because
	// nothing between the two has a reason to look. A real creator always
	// has an object; anything registering null is a bug in the backend or in
	// a test, so it is refused where it happens rather than where it bites.
	if (ptr == nullptr)
		throw std::runtime_error(std::string("Error : refusing to register a ") + type
								 + " handle with no payload.");

	const std::string key = std::string(type) + ":" + std::to_string(mEntries.size() + 1);
	mEntries.push_back({key, Entry{type, std::move(ptr), std::move(info)}});
	return key;
}

const std::shared_ptr<void>* Handles::Find(const std::string& key, const char* type) const
{
	for (const auto& e : mEntries)
		if (e.first == key && e.second.type == type)
			return &e.second.ptr;
	return nullptr;
}

const std::string* Handles::Info(const std::string& key) const
{
	for (const auto& e : mEntries)
		if (e.first == key)
			return &e.second.info;
	return nullptr;
}

void Handles::Clear() { mEntries.clear(); }

std::size_t Handles::Count() const { return mEntries.size(); }

// ---------------------------------------------------------------------------
// Result

Result Take(void* returned)
{
	if (returned == nullptr)
		throw std::runtime_error("Error : an adapter returned nothing at all.");
	std::unique_ptr<Result> owned(static_cast<Result*>(returned));
	return std::move(*owned);
}

void SetInFormulaWizard(bool yes) { gInFormulaWizard = yes; }

namespace {
std::vector<std::pair<std::string, std::string>> gHostInfo;
}  // namespace

void SetHostInfo(const std::string& key, std::string value)
{
	for (auto& e : gHostInfo)
	{
		if (e.first == key)
		{
			e.second = std::move(value);
			return;
		}
	}
	gHostInfo.push_back({key, std::move(value)});
}

}  // namespace portable

// ---------------------------------------------------------------------------
// the nx_host.h contract

bool in_formula_wizard()
{
	return portable::gInFormulaWizard;
}

void clear_handles()
{
	portable::Handles::Instance().Clear();
}

std::size_t handle_count()
{
	return portable::Handles::Instance().Count();
}

std::string host_info(const char* key)
{
	if (key == nullptr)
		return std::string();
	for (const auto& e : portable::gHostInfo)
		if (e.first == key)
			return e.second;
	return std::string();
}

template <class Abi>
std::string In<Abi>::text(typename Abi::Text raw) const
{
	if constexpr (std::is_same_v<typename Abi::Text, const wchar_t*>)
		return portable::narrow(raw);
	else
		return raw ? std::string(raw) : std::string();
}

template <class Abi>
template <class T>
T In<Abi>::scalar(typename Abi::Oper op, const char* name, unsigned conv, T dflt) const
{
	T out = T();
	return portable::read_scalar(portable::deref(op), name, conv, out) ? out : dflt;
}

template <class Abi>
template <class T>
std::optional<T> In<Abi>::opt_scalar(typename Abi::Oper op, const char* name,
									 unsigned conv) const
{
	T out = T();
	if (!portable::read_scalar(portable::deref(op), name, conv, out))
		return std::nullopt;
	return out;
}

template <class Abi>
template <class T>
std::vector<T> In<Abi>::vector(typename Abi::Oper op, const char* name, unsigned conv) const
{
	const portable::Oper& o = portable::deref(op);
	std::vector<T> out;
	for (const portable::Oper* cell : portable::extent(o, name, conv))
		out.push_back(portable::read_cell<T>(*cell, name, conv));
	return out;
}

template <class Abi>
template <class T>
Matrix<T> In<Abi>::matrix(typename Abi::Oper op, const char* name, unsigned conv) const
{
	const portable::Oper& o = portable::deref(op);
	if (o.kind != portable::Oper::Kind::Array)
	{
		if (portable::is_absent(o))
		{
			if ((conv & Conv::RejectNullArray) != 0)
				portable::reject(name, "cannot be empty");
			return Matrix<T>();
		}
		Matrix<T> one(1, 1);
		one(0, 0) = portable::read_cell<T>(o, name, conv);
		return one;
	}

	Matrix<T> out(o.rows, o.cols);
	for (std::size_t r = 0; r < o.rows; ++r)
		for (std::size_t c = 0; c < o.cols; ++c)
			out(r, c) = portable::read_cell<T>(o.at(r, c), name, conv);
	return out;
}

template <class Abi>
template <class T>
NxHandle<T> In<Abi>::handle(typename Abi::Text raw, const char* type) const
{
	const std::string key = text(raw);
	const std::shared_ptr<void>* found = portable::Handles::Instance().Find(key, type);
	if (found == nullptr)
		throw std::runtime_error("Error : '" + key + "' is not a live " + type + ".");

	NxHandle<T> out;
	out.ptr = std::static_pointer_cast<T>(*found);
	if (const std::string* info = portable::Handles::Instance().Info(key))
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

	const portable::Oper& o = portable::deref(op);
	if (portable::is_absent(o) || o.kind != portable::Oper::Kind::Text)
		return nullptr;

	const std::shared_ptr<void>* found =
		portable::Handles::Instance().Find(o.text, type);
	if (found == nullptr)
		return nullptr;

	slot = NxHandle<T>();
	slot.ptr = std::static_pointer_cast<T>(*found);
	if (const std::string* info = portable::Handles::Instance().Info(o.text))
		slot.info = *info;
	return &slot;
}

template <class Abi>
template <class T>
bool In<Abi>::try_handle(typename Abi::Oper op, NxHandle<T>& out, const char* type) const
{
	const portable::Oper& o = portable::deref(op);
	if (o.kind != portable::Oper::Kind::Text)
		return false;

	const std::shared_ptr<void>* found =
		portable::Handles::Instance().Find(o.text, type);
	if (found == nullptr)
		return false;

	out.ptr = std::static_pointer_cast<T>(*found);
	if (const std::string* info = portable::Handles::Instance().Info(o.text))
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
	switch (portable::scalar_rules<T>(portable::deref(op), conv, v, why)) {
	case portable::Rule::Value:
		out = std::move(v);
		return true;
	case portable::Rule::Default:
		out = std::move(dflt);
		return true;
	case portable::Rule::Refused:
		break;
	}
	return false;
}

template <class Abi>
template <class T>
bool In<Abi>::try_vector(typename Abi::Oper op, std::vector<T>& out) const
{
	const portable::Oper& o = portable::deref(op);
	if (o.kind != portable::Oper::Kind::Array)
		return false;
	out.clear();
	for (const portable::Oper& cell : o.cells)
	{
		T v = T();
		if (!portable::Scalar<T>::read(cell, v))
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
	auto* r = new portable::Result;
	r->status = mFailed ? portable::Result::Status::Failed
						: portable::Result::Status::Ok;
	r->error = mError;
	r->value = mValue;

	// A handle has to be registered before it leaves, or the text in the cell
	// names nothing and the next function to be handed it fails. The 72
	// HandleCreator functions all arrive here.
	if (!mFailed && mValue.kind() == Value::Kind::Handle)
	{
		r->handle_key = portable::Handles::Instance().Add(
			mValue.handle_type(), mValue.handle_ptr(), mValue.handle_info());
	}
	return r;
}

template <class Abi>
typename Abi::Ret Out<Abi>::not_available()
{
	auto* r = new portable::Result;
	r->status = portable::Result::Status::NotAvailable;
	return r;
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
// nx_host.h is declarations only, so every (Abi, T) pair the adapters use has
// to be instantiated here. The lists come from the generator, which derives
// them by reading back the adapters it produced in the same run -- keeping
// them by hand would put a second copy of the model's shape in a file nothing
// checks.

#include "nx_instantiations.gen.h"

#define NX_ABI Abi4
#include "nx_instantiate_in.inc"
#undef NX_ABI

#define NX_ABI Abi12
#include "nx_instantiate_in.inc"
#undef NX_ABI
