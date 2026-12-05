#ifndef __NX_DISCOUNTLOC_BOOTSTRAPSWEEPS_H__
#define __NX_DISCOUNTLOC_BOOTSTRAPSWEEPS_H__

// Re-sweep a pillar-by-pillar bootstrap until every instrument reprices.
//
// Every curve bootstrap in the library solves its pillars once, in maturity
// order: pillar i is solved against a curve that only reaches pillar i. With a
// local interpolant (the two-point rules of NxSmartVectorImp: 'l', 's', 't',
// 'f') an instrument only sees the curve up to its own maturity, so adding
// later pillars cannot disturb it and one pass is exact. Hagan-West ('m',
// NxMonotoneConvex) is global: every pillar added re-estimates the node
// forwards on both sides, so the earlier instruments drift off their quotes --
// measured 0.019 bp (EUR), 0.035 bp (USD) and 0.45 bp on a steep curve
// (tests/test_bootstrap.cpp), concentrated at the first swap pillar.
//
// The remedy is Gauss-Seidel: after the first pass, which is left as is, sweep the instruments again and re-solve only those whose residual on
// the current curve is outside the solver's own tolerance; stop when a sweep
// finds nothing to do. The "repriced" test MUST be the solver's own
// convergence test, with the same accuracy, so that:
//   - a curve one pass already fits (every local interpolant) costs one
//     repricing per instrument and does not change by a single bit -- the
//     one exception is NxOisShape with FOMC steps, whose step stage moves the
//     instruments off their quotes in any interpolation, and which is
//     therefore swept a second time after it;
//   - a Hagan-West curve ends with every instrument inside that tolerance.
// Each later pillar moves an earlier one by a small fraction of its own move,
// so the sweeps contract fast (two or three in practice). The cap only guards
// against a pathological input: reaching it leaves the curve as the last sweep
// had it and raises nothing, so no curve that built before this change fails
// to build after it. tests/test_bootstrap.cpp measures what the sweeps reach.

namespace NitroX
{
	const int kBootstrapMaxSweeps = 50;

	// The default accuracy of every curve solver this is used with
	// (NxIborShape::CalibBaseZc, NxOisShape::CalibDevZc,
	// NxCalibBond::CalibZcCurve): the "repriced" test must use the same one.
	const double kBootstrapAccuracy = 0.000000001;

	// repriced(i): does instrument i reprice on the curve as it stands -- the
	//              solver's own |model - target| < accuracy test.
	// solve(i):    re-solve instrument i's pillar (the bootstrap's own solver).
	// Returns the number of sweeps that re-solved at least one pillar.
	template <class Repriced, class Solve>
	int ResweepUntilRepriced(int nbInstruments, Repriced repriced, Solve solve,
	                         int maxSweeps = kBootstrapMaxSweeps)
	{
		int sweep;
		for(sweep = 0; sweep < maxSweeps; ++sweep)
		{
			bool moved = false;
			for(int i = 0; i < nbInstruments; ++i)
			{
				if(!repriced(i))
				{
					solve(i);
					moved = true;
				}
			}
			if(!moved)return sweep;
		}
		return sweep;
	}
}

#endif /* __NX_DISCOUNTLOC_BOOTSTRAPSWEEPS_H__ */
