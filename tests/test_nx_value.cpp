// nx::Value -- the result a ported _Impl body hands back.
//
// A body does not write into an Excel type directly; it returns a Value,
// and a backend has to be able to read it
// back out to build an XLOPER, so what is asserted here is mostly the reading
// half: that the kind is what was put in, that each accessor returns it, and
// that asking for the wrong one is an error rather than an empty cell.
//
// Two properties are load-bearing and easy to lose in a later refactor:
//
//   * a handle can be built from a type this translation unit never sees the
//     definition of. nx_handles.gen.h only forward-declares the 43 payload
//     classes, so if Value ever needs a complete T -- typeid, sizeof, its own
//     deleter -- the generated header stops compiling. Opaque below is never
//     defined, and that is the point of it.
//
//   * the pointee still dies. Type erasure through shared_ptr<void> keeps the
//     original control block, so the real destructor runs; Widget counts its
//     own destructions to prove it.
//
// Vector orientation is asserted for the same reason it exists: the bodies
// call FromVector2(res, ResultInRow) and 28 functions would transpose
// silently if it were dropped.

#include "nx_test.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "nx_host.h"

// Never defined. Declaring a handle to it, and making a Value from that, must
// still compile.
class Opaque;

namespace nx
{
	template<>
	struct HandleTraits<Opaque>
	{
		static constexpr const char* name = "OpaquePtr";
	};
}

namespace
{
	struct Widget
	{
		static int & Destroyed() { static int n = 0; return n; }
		~Widget() { ++Destroyed(); }
	};
}

namespace nx
{
	template<>
	struct HandleTraits<Widget>
	{
		static constexpr const char* name = "WidgetPtr";
	};
}

namespace
{
	void Scalars()
	{
		nxtest::Section("scalars");

		const nx::Value nil;
		nxtest::Check(nil.kind() == nx::Value::Kind::Nil,
			"a default Value is empty");

		const nx::Value yes(true);
		nxtest::Check(yes.kind() == nx::Value::Kind::Boolean && yes.boolean(),
			"a bool round-trips");

		// Reason: long and double are separate kinds because Excel shows an
		// integer differently from a formatted double, and the model
		// distinguishes Int from Double per argument.
		const nx::Value count(42L);
		nxtest::Check(count.kind() == nx::Value::Kind::Integer && count.integer() == 42,
			"a long round-trips and stays an integer");

		const nx::Value rate(0.0325);
		nxtest::Check(rate.kind() == nx::Value::Kind::Number, "a double is a number");
		nxtest::CheckClose(rate.number(), 0.0325, 0.0, "the double is unchanged");

		const nx::Value text(std::string("EUR"));
		nxtest::Check(text.kind() == nx::Value::Kind::Text && text.text() == "EUR",
			"a string round-trips");
	}

	void Vectors()
	{
		nxtest::Section("vectors carry their orientation");

		const nx::Value row(std::vector<double>{1.0, 2.0, 3.0});
		nxtest::Check(row.kind() == nx::Value::Kind::Numbers,
			"a vector of doubles is Numbers");
		nxtest::Check(row.numbers().size() == 3 && row.numbers()[2] == 3.0,
			"the contents survive");
		nxtest::Check(row.orient() == nx::Value::Orient::Row,
			"a row is the default, matching ResultInRow defaulting to true");

		const nx::Value col(std::vector<double>{1.0}, nx::Value::Orient::Column);
		nxtest::Check(col.orient() == nx::Value::Orient::Column,
			"a column stays a column");

		const nx::Value names(std::vector<std::string>{"EUR", "USD"},
							  nx::Value::Orient::Column);
		nxtest::Check(names.kind() == nx::Value::Kind::Texts
				&& names.texts().size() == 2
				&& names.texts()[1] == "USD"
				&& names.orient() == nx::Value::Orient::Column,
			"a vector of strings keeps both contents and orientation");
	}

	void Tables()
	{
		nxtest::Section("tables");

		nx::Matrix<double> m(2, 3);
		m(0, 0) = 1.0;
		m(1, 2) = 6.0;

		const nx::Value v(std::move(m));
		nxtest::Check(v.kind() == nx::Value::Kind::Table, "a Matrix<double> is a Table");
		nxtest::Check(v.table().Rows() == 2 && v.table().Cols() == 3,
			"the shape survives");
		nxtest::CheckClose(v.table()(1, 2), 6.0, 0.0, "and so do the cells");
	}

	void Grids()
	{
		nxtest::Section("grids mix types");

		// Reason: exactly one function builds a mixed rectangle today --
		// NitroX_VersionInfo, which pairs labels with values and ends with a
		// bool. Without Grid that bool would have to be flattened to text,
		// which changes what the cell contains.
		std::vector<nx::Value> cells;
		cells.push_back(nx::Value(std::string("Version")));
		cells.push_back(nx::Value(std::string("3.0")));
		cells.push_back(nx::Value(std::string("Debug")));
		cells.push_back(nx::Value(false));

		const nx::Value g = nx::Value::grid(2, 2, std::move(cells));
		nxtest::Check(g.kind() == nx::Value::Kind::Grid, "a grid is a Grid");
		nxtest::Check(g.rows() == 2 && g.cols() == 2, "the shape survives");
		nxtest::Check(g.cell(0, 0).text() == "Version", "cells are row-major");
		nxtest::Check(g.cell(1, 1).kind() == nx::Value::Kind::Boolean
				&& !g.cell(1, 1).boolean(),
			"a cell keeps its own kind");

		nxtest::CheckThrows([]{ nx::Value::grid(2, 2, std::vector<nx::Value>(3)); },
			"needs 4 cells",
			"a grid whose cell count does not match its shape is rejected");

		nxtest::CheckThrows([&]{ (void)g.cell(2, 0); },
			"outside a grid",
			"reading past the last row is rejected");
	}

	void Handles()
	{
		nxtest::Section("handles");

		Widget::Destroyed() = 0;
		{
			nx::NxHandle<Widget> h;
			h.ptr = std::make_shared<Widget>();
			h.info = "EUR 5Y";

			const nx::Value v(std::move(h));
			nxtest::Check(v.kind() == nx::Value::Kind::Handle, "a handle is a Handle");
			nxtest::Check(std::string(v.handle_type()) == "WidgetPtr",
				"the type name comes from HandleTraits, not from typeid");
			nxtest::Check(v.handle_info() == "EUR 5Y",
				"the info string a cell displays survives");
			nxtest::Check(v.handle_ptr() != nullptr, "and so does the pointer");
			nxtest::Check(Widget::Destroyed() == 0, "the payload is still alive");
		}
		nxtest::Check(Widget::Destroyed() == 1,
			"erasing to shared_ptr<void> still runs the real destructor");
	}

	void IncompletePayload()
	{
		nxtest::Section("a handle to an incomplete type");

		// Opaque is declared and never defined. This has to compile, because
		// nx_handles.gen.h forward-declares all 43 payload classes and builds
		// handles to them the same way.
		nx::NxHandle<Opaque> h;
		h.info = "never dereferenced";

		const nx::Value v(std::move(h));
		nxtest::Check(std::string(v.handle_type()) == "OpaquePtr",
			"a Value can be built from a handle whose payload is never defined");
		nxtest::Check(v.handle_ptr() == nullptr, "a null payload stays null");
	}

	void WrongKind()
	{
		nxtest::Section("reading the wrong arm");

		// Reason: a backend that reaches for the wrong accessor is a bug, and
		// returning a default would put an empty or zero cell in a sheet that
		// nobody would question. It has to be loud.
		const nx::Value rate(0.0325);

		nxtest::CheckThrows([&]{ (void)rate.text(); },
			"not text",
			"asking a number for text says what it actually is");

		nxtest::CheckThrows([&]{ (void)rate.numbers(); },
			"not a vector of numbers",
			"asking a scalar for a vector is rejected");

		nxtest::CheckThrows([&]{ (void)rate.handle_type(); },
			"not a handle",
			"asking a number for a handle is rejected");

		const nx::Value nil;
		nxtest::CheckThrows([&]{ (void)nil.number(); },
			"empty",
			"an empty Value names itself rather than yielding 0");

		nxtest::CheckThrows([&]{ (void)rate.orient(); },
			"not a vector",
			"orientation is meaningless for a scalar and says so");
	}
}

int main()
{
	nxtest::Run("Scalars", Scalars);
	nxtest::Run("Vectors", Vectors);
	nxtest::Run("Tables", Tables);
	nxtest::Run("Grids", Grids);
	nxtest::Run("Handles", Handles);
	nxtest::Run("IncompletePayload", IncompletePayload);
	nxtest::Run("WrongKind", WrongKind);

	return nxtest::Report("test_nx_value");
}
