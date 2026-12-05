// nxData.OisIndex through the generated Excel layer -- the input shapes the
// USD demo workbook exercises.
//
//   * An omitted DiracBasis was refused: "argument DiracBasis is required but
//     was not supplied". The model marks it Optional, which XLL+ read as
//     XLA_DEFAULT_EMPTY; the generated decode passed no rule at all. Fixed by
//     Conv::MissingToDefault.
//
//   * A cleared row in the custom periods (how SR3 futures enter) was refused
//     -- "argument CustomStartDates contains an empty cell" -- and every
//     object built on the curve failed with it. A row with no start, no end
//     and no quote is now skipped;
//     a row with only one of its dates is still refused, by row number.
//
//   * SR3 futures can come in as objects (nxData.Sr3Future handles in the
//     Futures range). The checks below build
//     the same curve both ways and compare.
//
//   * A blank cell in DiracDates or StepDates is read as date 0 by the
//     conversion (CellBlankToDefault | FillAll). The note said that passes
//     dates in 1900 to the library. It does not: the body drops every serial
//     at or before the epoch, and the matching rate with it. These checks pin
//     that, so a table with spare rows is safe to hand over as it stands.
//
// The curve is the suite's flat 3% EUR one, stripped through OIS instead of
// ibor, and every comparison is between two builds of it -- so the checks
// are about what the inputs mean, not about golden numbers.

#include "nx_test.h"

#include <cmath>
#include <string>
#include <vector>

#include "NX_Date.h"
#include "nx_exports.gen.h"
#include "nx_host_portable.h"
#include "nx_test_world.h"

using nx::portable::Handles;
using nx::portable::Oper;
using nx::portable::Result;
using nx::portable::Take;

namespace
{
	long Serial(int d, int m, int y) { return NitroX::Date(d, m, y).ExcelJulian(); }

	/// One column of cells, as a sheet passes a range.
	Oper Column(std::vector<Oper> cells)
	{
		const std::size_t n = cells.size();
		return Oper::Grid(n, 1, std::move(cells));
	}

	/// What nxData.OisIndex is called with. Missing means the argument was
	/// left out of the formula.
	struct OisInputs
	{
		Oper diracDates = Oper::Missing();
		Oper diracRates = Oper::Missing();
		Oper diracBasis = Oper::Str("MM");
		Oper stepDates = Oper::Missing();
		Oper customStart = Oper::Missing();
		Oper customEnd = Oper::Missing();
		Oper customQuotes = Oper::Missing();
		Oper futures = Oper::Missing();
	};

	/// The OIS data, or the refusal.
	Result OisData(const nxtest::World& w, const OisInputs& in)
	{
		const Oper tenors = Oper::Col(std::vector<std::string>{"1Y", "2Y", "5Y", "10Y", "30Y"});
		const Oper quotes = Oper::Col(std::vector<double>(5, nxtest::FlatRate()));
		const Oper missing = Oper::Missing();
		const Oper info = Oper::Str("ois");

		return Take(nxData_OisIndex_4(w.indexParam.c_str(), nxtest::FlatRate(), &tenors,
									  &quotes, &in.diracDates, &in.diracRates,
									  &in.diracBasis, &in.stepDates, &missing, &missing,
									  &missing, &missing, &in.customStart, &in.customEnd,
									  &in.customQuotes, &info, &missing, &in.futures));
	}

	/// Spot discount factors off the OIS discount curve at a few dates.
	std::vector<double> Dfs(const nxtest::World& w, const OisInputs& in)
	{
		const Result data = OisData(w, in);
		if (!data.ok())
			throw std::string("nxData.OisIndex failed: ") + data.error;

		const Oper start = Oper::Num(static_cast<double>(nxtest::Today()));
		const Oper missing = Oper::Missing();
		const Oper interp = Oper::Str("l");
		const Oper info = Oper::Str("");
		const Result shape = Take(nxStrip_BuildOisShape_4(data.handle_key.c_str(), &start,
														  &missing, &interp, &info));
		if (!shape.ok())
			throw std::string("nxStrip.BuildOisShape failed: ") + shape.error;

		const Oper noTenors = Oper::Col(std::vector<std::string>{});
		const Oper noQuotes = Oper::Col(std::vector<double>{});
		const Result curve = Take(nxStrip_BuildLocalDiscount_4(
			shape.handle_key.c_str(), &noTenors, &noQuotes, "A", "AA", &info));
		if (!curve.ok())
			throw std::string("nxStrip.BuildLocalDiscount failed: ") + curve.error;

		const Oper curveCell = Oper::Str(curve.handle_key);
		const Oper spot = Oper::Num(0);
		const Oper ccy = Oper::Str("EUR");
		std::vector<double> out;
		for (const long end : {Serial(16, 2, 2026), Serial(15, 7, 2026), Serial(15, 1, 2027),
							   Serial(15, 1, 2031), Serial(15, 1, 2036)}) {
			const Result r = Take(nxStrip_DiscountFactor_4(&curveCell, &spot, end, &ccy));
			if (!r.ok())
				throw std::string("nxStrip.DiscountFactor failed: ") + r.error;
			out.push_back(r.value.number());
		}
		return out;
	}

	void CheckSameCurve(const std::vector<double>& got, const std::vector<double>& want,
						const std::string& what)
	{
		nxtest::Check(got.size() == want.size(), what + ": as many factors");
		for (std::size_t i = 0; i < got.size() && i < want.size(); ++i)
			nxtest::CheckClose(got[i], want[i], 1e-15, what + ", factor " + std::to_string(i));
	}

	void OmittedDiracBasisIsAccepted()
	{
		nxtest::Section("nxData.OisIndex, DiracBasis left out");
		Handles::Instance().Clear();
		const nxtest::World w = nxtest::BuildWorld();

		OisInputs in;
		in.diracBasis = Oper::Missing();
		const Result r = OisData(w, in);
		nxtest::Check(r.ok(), std::string("builds, as it did under XLL+: ") + r.error);

		// Reason: the refusal was a decode rule, not the body -- so the other
		// Optional-without-BlankToDefault scalars must not fail either. They
		// are nxSwap.CrossCcyInit's RecIndex and PayIndex; test_xll_swaps
		// covers those.
		in.diracBasis = Oper::Bool(true);
		const Result wrong = OisData(w, in);
		nxtest::Check(!wrong.ok() && wrong.error.find("DiracBasis") != std::string::npos,
			std::string("while a value that is not text is still refused: ") + wrong.error);
	}

	void DiracBasisDoesNotMoveTheCurve()
	{
		nxtest::Section("the Dirac convention");
		Handles::Instance().Clear();
		const nxtest::World w = nxtest::BuildWorld();

		// A 25bp jump, read as a continuously compounded rate over one
		// calendar day of a 365.25-day year whatever the basis says.
		// Asserted as CURRENT behaviour: NxDiracs::SetDiracs takes the basis
		// and never reads it.
		OisInputs in;
		in.diracDates = Column({Oper::Num(static_cast<double>(Serial(30, 6, 2026)))});
		in.diracRates = Column({Oper::Num(0.0025)});

		in.diracBasis = Oper::Str("MM");
		const std::vector<double> mm = Dfs(w, in);
		in.diracBasis = Oper::Str("AA");
		const std::vector<double> aa = Dfs(w, in);
		in.diracBasis = Oper::Missing();
		const std::vector<double> omitted = Dfs(w, in);

		CheckSameCurve(aa, mm, "AA and MM give the same curve");
		CheckSameCurve(omitted, mm, "and so does leaving it out");

		// ...and the jump is there at all, or the checks above prove nothing.
		in.diracDates = Oper::Missing();
		in.diracRates = Oper::Missing();
		const std::vector<double> none = Dfs(w, in);
		bool moved = false;
		for (std::size_t i = 0; i < none.size() && i < mm.size(); ++i)
			moved = moved || std::abs(none[i] - mm[i]) > 1e-9;
		nxtest::Check(moved, "the jump moves the curve");
	}

	void BlankDateRowsAreDropped()
	{
		nxtest::Section("spare rows in DiracDates / StepDates");
		Handles::Instance().Clear();
		const nxtest::World w = nxtest::BuildWorld();

		const Oper jumpDate = Oper::Num(static_cast<double>(Serial(30, 6, 2026)));
		const Oper jumpRate = Oper::Num(0.0025);
		const Oper stepDate = Oper::Num(static_cast<double>(Serial(18, 3, 2026)));

		OisInputs tight;
		tight.diracDates = Column({jumpDate});
		tight.diracRates = Column({jumpRate});
		tight.stepDates = Column({stepDate});
		const std::vector<double> want = Dfs(w, tight);

		// The same table selected with three spare rows below it.
		OisInputs spare;
		spare.diracDates = Column({jumpDate, Oper::Blank(), Oper::Blank(), Oper::Blank()});
		spare.diracRates = Column({jumpRate, Oper::Blank(), Oper::Blank(), Oper::Blank()});
		spare.stepDates = Column({stepDate, Oper::Blank(), Oper::Blank(), Oper::Blank()});
		CheckSameCurve(Dfs(w, spare), want, "spare blank rows change nothing");

		// A gap in the middle of the table, and a formula that wrote 0.
		OisInputs gaps;
		gaps.diracDates = Column({Oper::Blank(), jumpDate, Oper::Num(0)});
		gaps.diracRates = Column({Oper::Blank(), jumpRate, Oper::Num(0)});
		gaps.stepDates = Column({Oper::Num(0), stepDate, Oper::Blank()});
		CheckSameCurve(Dfs(w, gaps), want, "nor do blank or zero rows between them");

		// "No steps" as an all-blank range is "no steps" -- the demo workbook
		// routes this through an IF between two calls, which is not needed.
		OisInputs omitted = tight;
		omitted.stepDates = Oper::Missing();
		OisInputs allBlank = tight;
		allBlank.stepDates = Column({Oper::Blank(), Oper::Blank(), Oper::Blank()});
		CheckSameCurve(Dfs(w, allBlank), Dfs(w, omitted),
			"an all-blank StepDates range is the same as leaving it out");
	}

	/// A date cell.
	Oper Day(int d, int m, int y) { return Oper::Num(static_cast<double>(Serial(d, m, y))); }

	void ClearedCustomRowsAreSkipped()
	{
		nxtest::Section("cleared rows in the custom periods (SR3 futures)");
		Handles::Instance().Clear();
		const nxtest::World w = nxtest::BuildWorld();

		// Two IMM quarters off the flat 3% level, so the periods move the curve.
		const Oper s1 = Day(18, 3, 2026), e1 = Day(17, 6, 2026), q1 = Oper::Num(0.032);
		const Oper s2 = Day(17, 6, 2026), e2 = Day(16, 9, 2026), q2 = Oper::Num(0.031);
		const Oper blank = Oper::Blank();

		OisInputs tight;
		tight.customStart = Column({s1, s2});
		tight.customEnd = Column({e1, e2});
		tight.customQuotes = Column({q1, q2});
		const std::vector<double> want = Dfs(w, tight);

		OisInputs none;
		bool moved = false;
		const std::vector<double> flat = Dfs(w, none);
		for (std::size_t i = 0; i < flat.size() && i < want.size(); ++i)
			moved = moved || std::abs(flat[i] - want[i]) > 1e-9;
		nxtest::Check(moved, "the periods move the curve, or the checks below prove nothing");

		// The demo's case: the first contract's row cleared, code to check.
		OisInputs first;
		first.customStart = Column({blank, s1, s2});
		first.customEnd = Column({blank, e1, e2});
		first.customQuotes = Column({blank, q1, q2});
		const Result r = OisData(w, first);
		nxtest::Check(r.ok(), std::string("a cleared first row builds: ") + r.error);
		if (r.ok())
			CheckSameCurve(Dfs(w, first), want, "and gives the curve without that row");

		// A cleared row in the middle, and spare rows below; a formula that
		// wrote "" reads as cleared too.
		OisInputs middle;
		middle.customStart = Column({s1, Oper::Str(""), s2, blank});
		middle.customEnd = Column({e1, Oper::Str(""), e2, blank});
		middle.customQuotes = Column({q1, blank, q2, blank});
		CheckSameCurve(Dfs(w, middle), want, "a cleared middle row changes nothing");

		// Dates but no price: the zero quote is skipped as before.
		OisInputs noPrice;
		noPrice.customStart = Column({s1, s2, Day(16, 9, 2026)});
		noPrice.customEnd = Column({e1, e2, Day(16, 12, 2026)});
		noPrice.customQuotes = Column({q1, q2, blank});
		CheckSameCurve(Dfs(w, noPrice), want, "a row with dates and no quote is skipped");
	}

	void HalfFilledCustomRowIsRefused()
	{
		nxtest::Section("a custom period with one date missing");
		Handles::Instance().Clear();
		const nxtest::World w = nxtest::BuildWorld();

		OisInputs in;
		in.customStart = Column({Day(18, 3, 2026), Day(17, 6, 2026)});
		in.customEnd = Column({Day(17, 6, 2026), Oper::Blank()});
		in.customQuotes = Column({Oper::Num(0.032), Oper::Num(0.031)});
		const Result r = OisData(w, in);
		nxtest::Check(!r.ok(), "is refused: a period needs both ends");
		nxtest::Check(r.error.find("row 2") != std::string::npos,
			std::string("and the error names the row: ") + r.error);

		// A quote with no dates at all is a half-filled row too.
		in.customEnd = Column({Day(17, 6, 2026), Oper::Num(0)});
		in.customStart = Column({Day(18, 3, 2026), Oper::Blank()});
		const Result q = OisData(w, in);
		nxtest::Check(!q.ok() && q.error.find("row 2") != std::string::npos,
			std::string("a quote without dates is refused too: ") + q.error);
	}

	/// An nxData.Sr3Future handle cell, or the refusal.
	Result Sr3(const char* code, double price, double convexityBp)
	{
		const Oper p = Oper::Num(price);
		const Oper c = Oper::Num(convexityBp);
		const Oper info = Oper::Str("");
		return Take(nxData_Sr3Future_4(code, &p, &c, &info));
	}

	Oper HandleCell(const Result& r)
	{
		if (!r.ok())
			throw std::string("nxData.Sr3Future failed: ") + r.error;
		return Oper::Str(r.handle_key);
	}

	void FutureObjectsGiveTheSameCurveAsRanges()
	{
		nxtest::Section("SR3 future objects vs the same futures as custom ranges");
		Handles::Instance().Clear();
		const nxtest::World w = nxtest::BuildWorld();

		// H26 and M26 off the flat 3% level, with a convexity in bp.
		const Result h26 = Sr3("H26", 96.80, 0.4);
		const Result m26 = Sr3("M26", 96.90, 0.9);

		OisInputs ranges;
		ranges.customStart = Column({Day(18, 3, 2026), Day(17, 6, 2026)});
		ranges.customEnd = Column({Day(17, 6, 2026), Day(16, 9, 2026)});
		ranges.customQuotes = Column({Oper::Num(0.032 - 0.4e-4), Oper::Num(0.031 - 0.9e-4)});
		const std::vector<double> want = Dfs(w, ranges);

		OisInputs objects;
		objects.futures = Column({HandleCell(h26), HandleCell(m26)});
		CheckSameCurve(Dfs(w, objects), want, "two handles give the curve the two ranges give");

		// Spare rows, a gap, and an unpriced contract change nothing.
		const Result unpriced = Sr3("U26", 0.0, 0.0);
		OisInputs spare;
		spare.futures = Column({Oper::Blank(), HandleCell(h26), HandleCell(unpriced),
								HandleCell(m26), Oper::Blank()});
		CheckSameCurve(Dfs(w, spare), want, "blank cells and an unpriced contract are skipped");

		// The flat curve, so the comparisons above are not vacuous.
		const std::vector<double> flat = Dfs(w, OisInputs{});
		bool moved = false;
		for (std::size_t i = 0; i < flat.size() && i < want.size(); ++i)
			moved = moved || std::abs(flat[i] - want[i]) > 1e-9;
		nxtest::Check(moved, "the futures move the curve");
	}

	void FutureObjectReadsBack()
	{
		nxtest::Section("nxData.FutureStart / FutureEnd / FutureForward");
		Handles::Instance().Clear();

		const Result z26 = Sr3("Z26", 96.42, 0.017);
		nxtest::Check(z26.ok(), "Z26 is made: " + z26.error);
		const Result start = Take(nxData_FutureStart_4(z26.handle_key.c_str()));
		const Result end = Take(nxData_FutureEnd_4(z26.handle_key.c_str()));
		const Result fwd = Take(nxData_FutureForward_4(z26.handle_key.c_str()));
		nxtest::Check(start.ok() && start.value.number() == static_cast<double>(Serial(16, 12, 2026)),
					  "Z26 starts on its IMM date, 2026-12-16");
		nxtest::Check(end.ok() && end.value.number() == static_cast<double>(Serial(17, 3, 2027)),
					  "and ends on H27's, 2027-03-17");
		nxtest::CheckClose(fwd.value.number(), 0.0358 - 0.017e-4, 1e-15,
						   "forward = (100 - 96.42) / 100 - 0.017 bp");
	}

	void BadFuturesAreRefused()
	{
		nxtest::Section("failure: a bad code, and a failed creator in the range");
		Handles::Instance().Clear();
		const nxtest::World w = nxtest::BuildWorld();

		const Result bad = Sr3("A26", 96.0, 0.0);
		nxtest::Check(!bad.ok() && bad.error.find("A26") != std::string::npos,
					  std::string("a code that is no month is refused: ") + bad.error);

		// The cell of a creator that failed holds its error text; the curve
		// must refuse it rather than drop the contract without a word.
		OisInputs in;
		in.futures = Column({HandleCell(Sr3("H26", 96.8, 0.0)), Oper::Str(bad.error)});
		const Result r = OisData(w, in);
		nxtest::Check(!r.ok() && r.error.find("Futures") != std::string::npos,
					  std::string("an error cell in Futures is refused, naming the argument: ") + r.error);
	}
}

int main()
{
	nxtest::Run("ClearedCustomRowsAreSkipped", ClearedCustomRowsAreSkipped);
	nxtest::Run("HalfFilledCustomRowIsRefused", HalfFilledCustomRowIsRefused);
	nxtest::Run("FutureObjectsGiveTheSameCurveAsRanges", FutureObjectsGiveTheSameCurveAsRanges);
	nxtest::Run("FutureObjectReadsBack", FutureObjectReadsBack);
	nxtest::Run("BadFuturesAreRefused", BadFuturesAreRefused);
	nxtest::Run("OmittedDiracBasisIsAccepted", OmittedDiracBasisIsAccepted);
	nxtest::Run("DiracBasisDoesNotMoveTheCurve", DiracBasisDoesNotMoveTheCurve);
	nxtest::Run("BlankDateRowsAreDropped", BlankDateRowsAreDropped);
	return nxtest::Report("test_xll_ois");
}
