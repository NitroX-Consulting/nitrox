// nx::Value -- what a ported _Impl body hands back, in a form a backend can
// read.
//
// The old wrappers wrote their result straight into a CXlOper, which is an
// XLL+ type: it is what tied 6,900 lines of pricing logic to a dead SDK. A
// ported body returns one of these instead, and the backend turns it into an
// XLOPER. Nothing here knows about Excel.
//
// Two decisions are worth stating, because both were forced by the shape of
// the existing code rather than chosen freely.
//
// Vectors carry an orientation. The bodies call FromVector2(res, ResultInRow)
// and the model carries that flag as a real argument ("Result vector is
// returned in a row if true (default value), in a column if false"). Dropping
// it would silently transpose 28 functions' results.
//
// Handles are type-erased behind a name. nx_handles.gen.h only
// forward-declares the 43 payload classes, so a complete type is not
// available where a Value is built -- no typeid, no sizeof. The identity
// comes from HandleTraits<T>::name, which the generator emits, and the
// shared_ptr's control block keeps the real deleter, so the pointee still
// dies correctly through a shared_ptr<void>.

#include "nx_host.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace nx {
namespace {

const char* kind_name(Value::Kind k)
{
	switch (k)
	{
	case Value::Kind::Nil:     return "empty";
	case Value::Kind::Boolean: return "a boolean";
	case Value::Kind::Integer: return "an integer";
	case Value::Kind::Number:  return "a number";
	case Value::Kind::Text:    return "text";
	case Value::Kind::Numbers: return "a vector of numbers";
	case Value::Kind::Texts:   return "a vector of text";
	case Value::Kind::Table:   return "a table of numbers";
	case Value::Kind::Grid:    return "a grid";
	case Value::Kind::Handle:  return "a handle";
	}
	return "of an unknown kind";
}

[[noreturn]] void wrong_kind(Value::Kind held, const char* wanted)
{
	throw std::runtime_error(std::string("Error : this result is ") + kind_name(held)
							 + ", not " + wanted + ".");
}

struct Handle {
	const char* type = "";
	std::shared_ptr<void> ptr;
	std::string info;
};

struct Grid {
	std::size_t rows = 0;
	std::size_t cols = 0;
	std::vector<Value> cells;
};

struct Oriented {
	std::vector<double> numbers;
	std::vector<std::string> texts;
	Value::Orient orient = Value::Orient::Row;
};

}  // namespace

struct Value::Rep {
	using Held = std::variant<std::monostate, bool, long, double, std::string, Oriented,
							  Matrix<double>, Grid, Handle>;
	Kind kind = Kind::Nil;
	Held held;
};

namespace {

std::shared_ptr<Value::Rep> make(Value::Kind kind, Value::Rep::Held held)
{
	auto rep = std::make_shared<Value::Rep>();
	rep->kind = kind;
	rep->held = std::move(held);
	return rep;
}

}  // namespace

Value::Value() = default;

Value::Value(bool v) : mRep(make(Kind::Boolean, v)) {}

Value::Value(long v) : mRep(make(Kind::Integer, v)) {}

Value::Value(double v) : mRep(make(Kind::Number, v)) {}

Value::Value(std::string v) : mRep(make(Kind::Text, std::move(v))) {}

Value::Value(std::vector<double> v, Orient orient)
	: mRep(make(Kind::Numbers, Oriented{std::move(v), {}, orient}))
{
}

Value::Value(std::vector<std::string> v, Orient orient)
	: mRep(make(Kind::Texts, Oriented{{}, std::move(v), orient}))
{
}

Value::Value(Matrix<double> v) : mRep(make(Kind::Table, std::move(v))) {}

Value Value::grid(std::size_t rows, std::size_t cols, std::vector<Value> cells)
{
	if (cells.size() != rows * cols)
		throw std::runtime_error("Error : a grid of " + std::to_string(rows) + " by "
								 + std::to_string(cols) + " needs "
								 + std::to_string(rows * cols) + " cells, not "
								 + std::to_string(cells.size()) + ".");
	Value out;
	out.mRep = make(Kind::Grid, Grid{rows, cols, std::move(cells)});
	return out;
}

void Value::set_handle(const char* type, std::shared_ptr<void> ptr, std::string info)
{
	mRep = make(Kind::Handle, Handle{type, std::move(ptr), std::move(info)});
}

Value::Kind Value::kind() const
{
	return mRep ? mRep->kind : Kind::Nil;
}

void Value::ensure(Kind want, const char* wanted) const
{
	if (!mRep || mRep->kind != want)
		wrong_kind(kind(), wanted);
}

bool Value::boolean() const
{
	ensure(Kind::Boolean, "a boolean");
	return std::get<bool>(mRep->held);
}

long Value::integer() const
{
	ensure(Kind::Integer, "an integer");
	return std::get<long>(mRep->held);
}

double Value::number() const
{
	ensure(Kind::Number, "a number");
	return std::get<double>(mRep->held);
}

const std::string& Value::text() const
{
	ensure(Kind::Text, "text");
	return std::get<std::string>(mRep->held);
}

const std::vector<double>& Value::numbers() const
{
	ensure(Kind::Numbers, "a vector of numbers");
	return std::get<Oriented>(mRep->held).numbers;
}

const std::vector<std::string>& Value::texts() const
{
	ensure(Kind::Texts, "a vector of text");
	return std::get<Oriented>(mRep->held).texts;
}

const Matrix<double>& Value::table() const
{
	ensure(Kind::Table, "a table of numbers");
	return std::get<Matrix<double>>(mRep->held);
}

Value::Orient Value::orient() const
{
	if (!mRep || (mRep->kind != Kind::Numbers && mRep->kind != Kind::Texts))
		wrong_kind(kind(), "a vector");
	return std::get<Oriented>(mRep->held).orient;
}

std::size_t Value::rows() const
{
	ensure(Kind::Grid, "a grid");
	return std::get<Grid>(mRep->held).rows;
}

std::size_t Value::cols() const
{
	ensure(Kind::Grid, "a grid");
	return std::get<Grid>(mRep->held).cols;
}

const Value& Value::cell(std::size_t r, std::size_t c) const
{
	ensure(Kind::Grid, "a grid");
	const Grid& g = std::get<Grid>(mRep->held);
	if (r >= g.rows || c >= g.cols)
		throw std::runtime_error("Error : cell (" + std::to_string(r) + ", "
								 + std::to_string(c) + ") is outside a grid of "
								 + std::to_string(g.rows) + " by "
								 + std::to_string(g.cols) + ".");
	return g.cells[r * g.cols + c];
}

const char* Value::handle_type() const
{
	ensure(Kind::Handle, "a handle");
	return std::get<Handle>(mRep->held).type;
}

const std::shared_ptr<void>& Value::handle_ptr() const
{
	ensure(Kind::Handle, "a handle");
	return std::get<Handle>(mRep->held).ptr;
}

const std::string& Value::handle_info() const
{
	ensure(Kind::Handle, "a handle");
	return std::get<Handle>(mRep->held).info;
}

}  // namespace nx
