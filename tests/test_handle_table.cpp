// The Excel backend's handle table -- the rules that keep it bounded.
//
// nx_handle_table.h holds them without Excel so they run on every compiler.
// What these cannot cover is Excel's side: that a creator registered '#' can
// read its own previous value, and that the calculation-ended event fires.
// That is measured in Excel (the USD demo stays at 183 live handles over ten
// full recalculations) and scripts/check-xll-loads.ps1 asserts it.

#include "nx_test.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "nx_handle_table.h"

using nx::HandleTable;
using namespace nxtest;

namespace
{
	std::shared_ptr<void> Payload() { return std::make_shared<int>(42); }

	/// A fake sheet: what each owner cell shows.
	struct Sheet {
		std::map<std::string, std::vector<std::string>> cells;

		HandleTable::ShownAt Reader() const
		{
			return [this](const std::string& owner) -> std::optional<std::vector<std::string>> {
				const auto it = cells.find(owner);
				if (it == cells.end())
					return std::nullopt;
				return it->second;
			};
		}
	};
}

int main()
{
	Run("A recalculated creator frees what its cell showed", []{
		Section("A recalculated creator frees what its cell showed");
		HandleTable t;
		const std::string first = t.Add("NxSwapPtr", Payload(), "", "1:0:2:0:2");
		CheckClose(static_cast<double>(t.Count()), 1, 0, "one handle after the first calculation");

		// The cell recalculates: it shows `first`, which goes; the new one lands.
		CheckClose(static_cast<double>(t.EvictShown({ first }, "1:0:2:0:2")), 1, 0, "one freed");
		const std::string second = t.Add("NxSwapPtr", Payload(), "", "1:0:2:0:2");
		CheckClose(static_cast<double>(t.Count()), 1, 0, "still one handle -- used to be two");
		Check(t.Find(first, "NxSwapPtr") == nullptr, "the old key no longer resolves");
		Check(t.Find(second, "NxSwapPtr") != nullptr, "the new one does");
		Check(first != second, "and keys are never reused");
	});

	Run("A cell never frees a handle another cell created", []{
		Section("A cell never frees a handle another cell created");
		// Edge: after a row insert the moved creator's key is recorded at the
		// address a new formula now occupies; a copy can show the original's key.
		HandleTable t;
		const std::string moved = t.Add("NxSwapPtr", Payload(), "", "1:0:2:0:2");
		CheckClose(static_cast<double>(t.EvictShown({ moved }, "1:1:2:1:2")), 0, 0,
			"a different cell showing the key frees nothing");
		CheckClose(static_cast<double>(t.EvictShown({ moved }, "2:0:2:0:2")), 0, 0,
			"nor does the same address on another sheet");
		CheckClose(static_cast<double>(t.EvictShown({ moved }, "")), 0, 0,
			"nor a call from outside any cell");
		CheckClose(static_cast<double>(t.EvictShown({ "Error : x", "3.14", "NxSwapPtr:999" }, "1:0:2:0:2")),
			0, 0, "text that is not a live key is ignored");
		Check(t.Find(moved, "NxSwapPtr") != nullptr, "the handle survives all of it");
	});

	Run("The sweep frees what a formula made and consumed", []{
		Section("The sweep frees what a formula made and consumed");
		HandleTable t;
		Sheet s;
		// =nxSwap.EndDate(nxSwap.VanillaInit(...)) in 1:4:7 -- the cell shows a date.
		const std::string nested = t.Add("NxSwapPtr", Payload(), "", "1:4:7:4:7");
		// =nxStrip.BuildLocalDiscount(...) in 1:5:7 -- the cell shows its key.
		const std::string shown = t.Add("NxLocalDiscountPtr", Payload(), "", "1:5:7:5:7");
		s.cells["1:4:7:4:7"] = {};             // a number: no text at all
		s.cells["1:5:7:5:7"] = { shown };

		CheckClose(static_cast<double>(t.SweepPending(s.Reader())), 1, 0, "one freed");
		Check(t.Find(nested, "NxSwapPtr") == nullptr, "the consumed one is gone");
		Check(t.Find(shown, "NxLocalDiscountPtr") != nullptr, "the shown one stays");
		CheckClose(static_cast<double>(t.PendingCount()), 0, 0, "and the queue is empty");
	});

	Run("The sweep only looks at this calculation, and keeps what it cannot read", []{
		Section("The sweep only looks at this calculation, and keeps what it cannot read");
		HandleTable t;
		Sheet s;
		// Created in an earlier calculation, then its cell moved: the old
		// address now shows something else. It must not be swept.
		const std::string earlier = t.Add("NxSwapPtr", Payload(), "", "1:0:2:0:2");
		s.cells["1:0:2:0:2"] = {};
		t.SweepPending([](const std::string&) { return std::vector<std::string>{ "NxSwapPtr:1" }; });
		CheckClose(static_cast<double>(t.SweepPending(s.Reader())), 0, 0,
			"a handle from an earlier calculation is not swept again");
		Check(t.Find(earlier, "NxSwapPtr") != nullptr, "and survives");

		// Failure case: the owner cannot be read (sheet deleted, workbook closed).
		const std::string unreadable = t.Add("NxSwapPtr", Payload(), "", "9:0:0:0:0");
		CheckClose(static_cast<double>(t.SweepPending(s.Reader())), 0, 0,
			"an unreadable owner frees nothing");
		Check(t.Find(unreadable, "NxSwapPtr") != nullptr, "the handle is kept");

		// No owner: VBA or a test called the creator. Never queued.
		t.Add("NxSwapPtr", Payload(), "");
		CheckClose(static_cast<double>(t.PendingCount()), 0, 0, "an ownerless handle is not queued");
	});

	Run("The sweep skips handles already freed, and reads each cell once", []{
		Section("The sweep skips handles already freed, and reads each cell once");
		HandleTable t;
		const std::string a = t.Add("NxSwapPtr", Payload(), "", "1:0:0:0:0");
		const std::string b = t.Add("NxSwapPtr", Payload(), "", "1:0:0:0:0");
		t.EvictShown({ a }, "1:0:0:0:0");  // rule 1 got there first
		int reads = 0;
		const std::size_t freed = t.SweepPending([&](const std::string&) {
			++reads;
			return std::optional<std::vector<std::string>>(std::vector<std::string>{});
		});
		CheckClose(static_cast<double>(freed), 1, 0, "only b is left to free");
		CheckClose(reads, 1, 0, "the shared owner was read once");
		CheckClose(static_cast<double>(t.Count()), 0, 0, "nothing left");
	});

	Run("Lookups, payload checks and Clear", []{
		Section("Lookups, payload checks and Clear");
		HandleTable t;
		const std::string k = t.Add("NxSwapPtr", Payload(), "info text", "1:0:0:0:0");
		Check(t.Find(k, "NxMatrixPtr") == nullptr, "a key of the wrong type does not resolve");
		Check(t.Info(k) != nullptr && *t.Info(k) == "info text", "info comes back");

		bool threw = false;
		try { t.Add("NxSwapPtr", nullptr, ""); }
		catch (const std::exception&) { threw = true; }
		Check(threw, "a null payload is refused");

		t.Clear();
		CheckClose(static_cast<double>(t.Count()), 0, 0, "Clear empties the table");
		CheckClose(static_cast<double>(t.PendingCount()), 0, 0, "and the sweep queue");
		const std::string after = t.Add("NxSwapPtr", Payload(), "");
		Check(after != k, "a key from before the flush is never handed out again");
	});

	return Report("handle_table");
}
