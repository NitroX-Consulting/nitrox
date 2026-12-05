#ifndef __NX_DISCOUNTLOC_PILLARRULES_H__
#define __NX_DISCOUNTLOC_PILLARRULES_H__

// What a curve does when two calibration quotes want the same pillar.
//
// Every bootstrap in the library places one value per pillar date -- a zero
// rate at an instrument's end date, a forward spread at its last fixing, a CPI
// level on the first of a month. Left alone, two quotes on one date overwrite
// each other silently, and which one survives depends on how std::sort happens
// to order two equal keys: a duplicate 5Y swap can leave the other 5Y quote
// 115 bp off. Pillars a few days apart are the other half of the problem: the
// curve has to bend between them, which gives absurd forwards (a FRA 18x24,
// which has no spot lag, beside a 2Y swap from spot).
//
// The rules:
//   1. Two quotes of the SAME kind on the same date are refused: the input is
//      ambiguous and only the user can say which one they meant.
//   2. A FRA or a future (in an OIS curve: a custom-dated period, which is how
//      futures are entered) beats a cash or swap pillar within
//      kNearPillarDays of it, the same date included. The cash or swap quote
//      is dropped.
//   3. Cash and a swap on the same date: the swap wins. Cash already yields to
//      FRAs in NxIborShape; this extends the same "cash for the short end,
//      swaps beyond" convention.
// Anchors -- the overnight rate or index fixing a calibration seeds itself
// with -- take no part: they are never dropped and never refused.
//
// Two quotes of the same kind a few days apart are kept: neither rule says
// which to prefer. (FRAs start from the trade date rather than spot, which
// is one source of such near-duplicates.)

#include <cstdio>
#include "NX_Error.h"
#include <cstdlib>
#include <string>
#include <vector>

#include "NX_Date.h"

namespace NitroX
{
	enum class PillarKind { Anchor, Cash, Swap, FraOrFuture };

	/// Rule 2's window, in calendar days between pillar dates.
	const long kNearPillarDays = 14;

	/// A calibration instrument and what kind of quote it came from.
	template <class T>
	struct TaggedPillar
	{
		T inst;
		PillarKind kind;
	};

	inline const char* PillarKindName(PillarKind kind)
	{
		switch(kind)
		{
		case PillarKind::Anchor: return "fixing";
		case PillarKind::Cash: return "cash";
		case PillarKind::Swap: return "swap";
		case PillarKind::FraOrFuture: return "FRA/futures";
		}
		return "instrument";
	}

	inline std::string PillarDateText(const Date & d)
	{
		char buf[16];
		std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", d.Year(), d.Month(), d.Day());
		return buf;
	}

	inline std::string PillarRateText(double rate)
	{
		char buf[32];
		std::snprintf(buf, sizeof(buf), "%.4f%%", rate * 100.0);
		return buf;
	}

	/// Applies the rules above and returns the surviving instruments, in the
	/// order they were given. Throws std::string on rule 1.
	///
	/// Args:
	///     pillars: every calibration instrument with its kind.
	///     key: the date the calibration places each instrument's pillar on.
	///     where: names the curve in the error message.
	template <class T, class KeyFn>
	std::vector<T> ResolvePillars(const std::vector<TaggedPillar<T>> & pillars, KeyFn key,
	                              const std::string & where)
	{
		const std::size_t n = pillars.size();
		std::vector<Date> keys;
		keys.reserve(n);
		for(std::size_t i = 0; i < n; ++i)
			keys.push_back(key(pillars[i].inst));

		// Rule 1: same kind, same date.
		for(std::size_t i = 0; i < n; ++i)
		{
			if(pillars[i].kind == PillarKind::Anchor) continue;
			for(std::size_t j = i + 1; j < n; ++j)
			{
				if(pillars[j].kind != pillars[i].kind || keys[j] != keys[i]) continue;
				throw NitroX::Error(std::string("Error : two ") + PillarKindName(pillars[i].kind)
					+ " quotes put a pillar on the same date, " + PillarDateText(keys[i])
					+ " (" + PillarRateText(pillars[i].inst.TargetRate()) + " and "
					+ PillarRateText(pillars[j].inst.TargetRate()) + "), in " + where
					+ ". A curve holds one value per date, so one would silently replace"
					  " the other; remove one of them.");
			}
		}

		std::vector<bool> dropped(n, false);
		for(std::size_t i = 0; i < n; ++i)
		{
			const PillarKind ki = pillars[i].kind;
			if(ki != PillarKind::Cash && ki != PillarKind::Swap) continue;
			for(std::size_t j = 0; j < n && !dropped[i]; ++j)
			{
				if(j == i) continue;
				const long gap = std::labs(keys[j] - keys[i]);
				// Rule 2: a FRA or future nearby wins.
				if(pillars[j].kind == PillarKind::FraOrFuture && gap <= kNearPillarDays)
					dropped[i] = true;
				// Rule 3: a swap on the same date beats cash.
				else if(ki == PillarKind::Cash && pillars[j].kind == PillarKind::Swap && gap == 0)
					dropped[i] = true;
			}
		}

		std::vector<T> kept;
		kept.reserve(n);
		for(std::size_t i = 0; i < n; ++i)
			if(!dropped[i]) kept.push_back(pillars[i].inst);
		return kept;
	}

	/// Rule 4, OIS curves only: the
	/// futures strip has priority. Every cash or swap pillar whose date falls
	/// in [first future's start, last future's end + kNearPillarDays] is
	/// dropped, so a sheet can keep every OIS tenor quoted and the futures
	/// still set the front of the curve. Gaps between contracts do not let a
	/// swap back in: the strip runs from the first priced future to the last.
	/// Swaps maturing before the first future starts (1W, often 1M) and after
	/// the strip are kept. Anchors and the futures themselves are untouched.
	///
	/// Reason: rule 2 alone only drops a swap within 14 days of a futures end
	/// date, so a 6M swap in the middle of a strip would be fitted beside the
	/// futures and the curve would have to bend between them, unless the
	/// user blanked those quotes by hand. IBOR curves keep rule 2 only: their FRA
	/// strips and swaps are a different convention, and changing it would move
	/// every existing IBOR curve.
	///
	/// Apply it before ResolvePillars, with the same key, in both the OIS shape
	/// and the OIS index, so the two calibrate to the same instruments.
	///
	/// Args:
	///     pillars: every calibration instrument with its kind.
	///     key: the date the calibration places each instrument's pillar on
	///          (a swap's maturity).
	///     futureStarts, futureEnds: the priced futures periods (an OIS
	///          curve's custom periods), same length; empty means no strip.
	template <class T, class KeyFn>
	std::vector<TaggedPillar<T>> DropSwapsInsideFuturesStrip(
		const std::vector<TaggedPillar<T>> & pillars, KeyFn key,
		const std::vector<Date> & futureStarts, const std::vector<Date> & futureEnds)
	{
		if(futureStarts.empty() || futureEnds.empty())
			return pillars;
		Date first = futureStarts[0];
		for(const Date & d : futureStarts)
			if(d < first) first = d;
		Date last = futureEnds[0];
		for(const Date & d : futureEnds)
			if(last < d) last = d;

		std::vector<TaggedPillar<T>> kept;
		kept.reserve(pillars.size());
		for(const TaggedPillar<T> & p : pillars)
		{
			const bool swapLike = p.kind == PillarKind::Cash || p.kind == PillarKind::Swap;
			const Date d = key(p.inst);
			const bool inside = !(d < first) && (d - last) <= kNearPillarDays;
			if(swapLike && inside) continue;
			kept.push_back(p);
		}
		return kept;
	}
}

#endif /* __NX_DISCOUNTLOC_PILLARRULES_H__ */
