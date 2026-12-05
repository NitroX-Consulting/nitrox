// nx_handle_table.h -- the Excel backend's handle table, without Excel in it.
//
// The table maps the text a handle-creating cell shows (`NxSwapPtr:7`) to the
// object behind it. It lives here, apart from nx_host_xll.cpp, for one reason:
// that file needs Excel to compile, and the rules below are the part worth
// testing on every compiler CI runs. tests/test_handle_table.cpp pins them.
//
// How the table stays bounded. Without these rules every recalculation of a
// creator would add an object and only a flush or unloading the add-in would
// remove any -- ~38,500 live after ten open/close cycles of the demo
// workbook. Two rules, and the Excel side only supplies what cells show:
//
//  1. EvictShown, during the call. A creator that recalculates frees the
//     handle its cell showed before -- the object it is replacing.
//  2. SweepPending, when the calculation ends. A handle created during it
//     that its cell does not show was consumed inside the formula
//     (`=nxSwap.EndDate(nxSwap.VanillaInit(...))`) and nothing can name it
//     again, so it goes.
//
// Both are decided by what cells show, never by address alone: an address
// goes stale when a row is inserted, and freeing by it would take an object
// from under the cell that moved.

#ifndef __NX_HANDLE_TABLE_H__
#define __NX_HANDLE_TABLE_H__

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nx {

class HandleTable {
public:
	/// What a cell shows, as text; nullopt when it could not be read.
	using ShownAt = std::function<std::optional<std::vector<std::string>>(const std::string& owner)>;

	/// Register a payload and return the text that identifies it.
	///
	/// `owner` names the cell whose formula created it, or is empty when the
	/// call did not come from a cell -- VBA, a test -- and the handle then
	/// lives until Clear(), as every handle did before. A handle with an owner
	/// is also queued for the next SweepPending().
	///
	/// Throws if `ptr` is null: a handle with no payload is found by name,
	/// handed to a body that looks live, and dereferenced -- a crash rather
	/// than an error, because nothing between the two has a reason to look.
	std::string Add(const char* type, std::shared_ptr<void> ptr, std::string info,
					std::string owner = std::string())
	{
		if (ptr == nullptr)
			throw std::runtime_error(std::string("Error : refusing to register a ")
									 + type + " handle with no payload.");

		std::string key = std::string(type) + ":" + std::to_string(mNext++);
		if (!owner.empty())
			mPending.push_back(key);
		mEntries.emplace(key, Entry{ type, std::move(ptr), std::move(info), std::move(owner) });
		return key;
	}

	/// The payload behind `key`, or null if the key names nothing live or
	/// names something of a different type.
	const std::shared_ptr<void>* Find(const std::string& key, const char* type) const
	{
		const auto it = mEntries.find(key);
		if (it == mEntries.end() || it->second.type != type)
			return nullptr;
		return &it->second.ptr;
	}

	/// The display string stored beside the payload, or null.
	const std::string* Info(const std::string& key) const
	{
		const auto it = mEntries.find(key);
		return it == mEntries.end() ? nullptr : &it->second.info;
	}

	/// Rule 1: free the handles `owner` created that it is showing.
	///
	/// `shown` is what the calling cell displays before its formula's new
	/// result lands: one text for a single cell, several for an array. Texts
	/// that are not live keys -- numbers as text, error messages, keys already
	/// freed -- are ignored, so passing the whole cell is safe. An empty owner
	/// frees nothing.
	///
	/// Reason for the owner check: a cell can show a key it did not create.
	/// Insert a row and a creator's key stays recorded at its old address,
	/// where a new formula may now sit; a copied creator may show the
	/// original's key until it recalculates. Requiring the recorded creator
	/// to be this cell makes both a no-op -- at worst one object outlives its
	/// cell, which is what used to happen to all of them.
	///
	/// Returns the number of handles freed.
	std::size_t EvictShown(const std::vector<std::string>& shown, const std::string& owner)
	{
		if (owner.empty())
			return 0;

		std::size_t freed = 0;
		for (const std::string& text : shown) {
			const auto it = mEntries.find(text);
			if (it != mEntries.end() && it->second.owner == owner) {
				mEntries.erase(it);
				++freed;
			}
		}
		return freed;
	}

	/// Rule 2: free every handle created since the last sweep that its owner
	/// cell is not showing now. Call when a calculation has ended.
	///
	/// `shown_at` reads a cell; each owner is read once. When it cannot be
	/// read (nullopt) its handles are kept -- an unreadable cell is not
	/// evidence that nothing refers to them.
	///
	/// Reason: only handles from this calculation are swept. One from an
	/// earlier calculation, still recorded at an address its cell has since
	/// left, may be shown by that cell at its new address; checking the old
	/// address would free it from under its dependents.
	///
	/// Returns the number of handles freed.
	std::size_t SweepPending(const ShownAt& shown_at)
	{
		std::vector<std::string> pending;
		pending.swap(mPending);

		std::map<std::string, std::optional<std::vector<std::string>>> seen;
		std::size_t freed = 0;
		for (const std::string& key : pending) {
			const auto it = mEntries.find(key);
			if (it == mEntries.end())
				continue;  // already freed by rule 1, or a flush

			const std::string& owner = it->second.owner;
			auto r = seen.find(owner);
			if (r == seen.end())
				r = seen.emplace(owner, shown_at(owner)).first;

			if (!r->second)
				continue;
			const std::vector<std::string>& shown = *r->second;
			if (std::find(shown.begin(), shown.end(), key) == shown.end()) {
				mEntries.erase(it);
				++freed;
			}
		}
		return freed;
	}

	/// Handles waiting for the next SweepPending().
	std::size_t PendingCount() const { return mPending.size(); }

	/// Forget everything.
	///
	/// Reason: the counter is NOT reset. A cell still holding "NxSwapPtr:7"
	/// after a flush must fail to resolve, not silently attach to whatever the
	/// next NxSwapPtr happens to be. That would be a wrong number rather than
	/// an error, which is the worse of the two outcomes. The same holds after
	/// either eviction rule, which is why keys are never reused at all.
	void Clear()
	{
		mEntries.clear();
		mPending.clear();
	}

	std::size_t Count() const { return mEntries.size(); }

private:
	struct Entry {
		std::string type;
		std::shared_ptr<void> ptr;
		std::string info;
		std::string owner;  ///< the creating cell, or empty
	};

	// Reason: hashed, not the vector it replaced. Every handle argument is a
	// lookup, and a table of thousands made a linear scan a visible cost.
	std::unordered_map<std::string, Entry> mEntries;
	std::vector<std::string> mPending;  ///< created since the last sweep
	std::size_t mNext = 1;
};

}  // namespace nx

#endif /* __NX_HANDLE_TABLE_H__ */
