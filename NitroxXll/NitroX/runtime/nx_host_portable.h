#ifndef __NX_HOST_PORTABLE_H__
#define __NX_HOST_PORTABLE_H__

// A backend for the generated Excel layer that is not Excel.
//
// The 160 adapters in generated/ speak only nx_host.h, so anything that
// implements that header can drive them. This is the implementation that has
// no Excel in it: arguments are plain in-process values, results come back as
// plain in-process values, and it builds and runs on clang, gcc and MSVC
// alike.
//
// It exists to fill a gap. The natural baseline for the migration would be
// the old XLL+ build's outputs, and that build cannot be produced on any
// current machine; so the library is the reference instead, and the wrapper
// is kept thin enough to test. Without
// a backend nothing could call an adapter at all, so the layer that will ship
// to Excel was the one part of the system with no coverage.
//
// What it is NOT: a simulator of Excel's coercion rules in full. It
// implements the conversion flags the model actually uses, which are listed
// in nx::Conv, and it is deliberate about the cases it refuses rather than
// guesses. Where Excel's real behaviour is subtler than this, the xll backend
// is the place that has to match it -- and the tests written against this one
// are what will say whether it does.

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "nx_host.h"

namespace nx {

/// One argument as a sheet would hand it over: a cell, or a rectangle of
/// cells. This is the type nx_host.h forward-declares as PortableCell, so
/// `Abi::Oper` is a `const Oper*` and nothing else converts to it.
struct PortableCell {
	enum class Kind {
		Missing,  ///< the argument was not supplied at all
		Blank,    ///< an empty cell
		Number,
		Boolean,
		Text,
		Array,
	};

	Kind kind = Kind::Missing;
	double number = 0.0;
	bool boolean = false;
	std::string text;
	std::size_t rows = 0;
	std::size_t cols = 0;
	std::vector<PortableCell> cells;  ///< row-major, rows * cols of them

	static PortableCell Missing();
	static PortableCell Blank();
	static PortableCell Num(double v);
	static PortableCell Bool(bool v);
	static PortableCell Str(std::string v);

	/// A horizontal range, as a sheet passes one across.
	static PortableCell Row(std::vector<double> v);
	static PortableCell Row(std::vector<std::string> v);
	/// A vertical range.
	static PortableCell Col(std::vector<double> v);
	static PortableCell Col(std::vector<std::string> v);

	static PortableCell Grid(std::size_t rows, std::size_t cols,
							 std::vector<PortableCell> cells);

	const PortableCell& at(std::size_t r, std::size_t c) const;
};

namespace portable {

/// The name this backend's own code and its tests use.
using Oper = ::nx::PortableCell;

/// The handle table.
///
/// Handles cross the boundary as text today -- every handle argument
/// registers as C/C%, and the 43 bridge classes carry a display string beside
/// the pointer -- so this backend keeps that contract rather than inventing a
/// numeric one. The spelling is its own (`NxMatrixPtr:1`); what matters is
/// that a handle goes out as text and comes back in as text, which is the
/// property the ported bodies depend on.
///
/// The xll backend also keeps handles as text (a key into its own table), so
/// no pointer is ever narrowed into a cell; see nx_host_xll.cpp.
class Handles {
public:
	static Handles& Instance();

	/// Register a payload and return the text that identifies it.
	std::string Add(const char* type, std::shared_ptr<void> ptr, std::string info);

	/// Look one up. Returns null if the text names nothing, or names
	/// something of a different type.
	const std::shared_ptr<void>* Find(const std::string& key, const char* type) const;

	const std::string* Info(const std::string& key) const;

	/// Forget everything. Tests call this so one case cannot see another's
	/// handles.
	void Clear();

	std::size_t Count() const;

private:
	Handles() = default;
	struct Entry {
		std::string type;
		std::shared_ptr<void> ptr;
		std::string info;
	};
	std::vector<std::pair<std::string, Entry>> mEntries;
};

/// What an export returned. `Abi::Ret` is an owning `Result*` in this
/// backend, which Take() adopts.
struct Result {
	enum class Status { Ok, Failed, NotAvailable };

	Status status = Status::Ok;
	std::string error;  ///< set when status is Failed
	Value value;

	/// The text a handle-creating function puts in the cell.
	///
	/// Registering the payload is the backend's job, not the body's: a body
	/// returns a Value holding the handle, and release() is where that
	/// becomes something a sheet can hold and hand back. Empty unless the
	/// result is a handle.
	std::string handle_key;

	bool ok() const { return status == Status::Ok; }
};

/// Adopt what an export returned, freeing the backend's copy.
Result Take(void* returned);

/// Set what host_info() answers for one key. Tests use it so the version
/// cells have something deterministic in them; a real backend reads the
/// add-in's version resource instead.
void SetHostInfo(const std::string& key, std::string value);

/// Make in_formula_wizard() answer `yes` until this is called again.
///
/// 150 of the 160 functions are registered HideInFormulaWizard and return
/// #N/A there; that branch is generated into every one of their exports and
/// would otherwise never be exercised.
void SetInFormulaWizard(bool yes);

}  // namespace portable
}  // namespace nx

#endif /* __NX_HOST_PORTABLE_H__ */
