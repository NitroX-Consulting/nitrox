// Hagan-West monotone convex interpolation tests: negative rates, the bound on
// the last interior node, the forward beyond the last pillar, and one-pillar
// curves and recalibration.
//
// "was" comments give the wrong value an earlier version of the interpolator
// produced, so a reader can see what each check guards against.

#include "nx_test.h"

#include <vector>
#include "NX_ZcCurve_NxHaganWest.h"

using namespace NitroX;
using namespace nxtest;

namespace
{
	// A standard pillar set, 1M to 10Y.
	std::vector<double> StandardTerms()
	{
		std::vector<double> t;
		t.push_back(1.0/12); t.push_back(3.0/12); t.push_back(6.0/12);
		t.push_back(1); t.push_back(2); t.push_back(3);
		t.push_back(5); t.push_back(7); t.push_back(10);
		return t;
	}

	// A flat zero curve must interpolate to exactly that rate everywhere, and
	// its instantaneous forward must equal it too. This is the single most
	// important property of the interpolator, and the one a positivity collar
	// on the node forwards breaks for negative rates.
	void CheckFlat(double r, const char* label)
	{
		std::vector<double> t = StandardTerms();
		std::vector<double> v(t.size(), r);
		NxMonotoneConvex mc;
		mc.FiEstimates(t, v);

		const double probe[] = { 0.02, 0.05, 0.15, 0.4, 0.8, 1.5, 2.5, 4.0, 6.0, 8.0, 9.9 };
		for(size_t i = 0; i < sizeof(probe)/sizeof(probe[0]); ++i)
		{
			char buf[160];
			std::snprintf(buf, sizeof buf, "%s: r(%.2f)", label, probe[i]);
			CheckClose(mc.Interpolant(probe[i]), r, 1e-12, buf);
			std::snprintf(buf, sizeof buf, "%s: fwd(%.2f)", label, probe[i]);
			CheckClose(mc.Forward(probe[i]), r, 1e-12, buf);
		}
	}
}

int main()
{
	Run("A flat positive curve is reproduced exactly (regression guard)", []{
		Section("A flat positive curve is reproduced exactly (regression guard)");
		// This already held before the change and must keep holding: the whole
		// point of the sign-aware collar is that nothing moves when forwards are
		// positive.
		CheckFlat(0.03, "flat +3%");
		CheckFlat(0.0001, "flat +1bp");
	});

	Run("A flat negative curve is reproduced exactly", []{
		Section("A flat negative curve is reproduced exactly");
		// Was: r(0.05) = -0.540%, r(0.15) = -0.473%, r(0.40) = -0.515%, with
		// instantaneous forwards of -0.72% / -0.75%, because the positivity collar
		// clipped every node forward to zero.
		CheckFlat(-0.005, "flat -0.50%");
		CheckFlat(-0.001, "flat -0.10%");
	});

	Run("Pillars are honoured exactly, whatever the sign", []{
		Section("Pillars are honoured exactly, whatever the sign");
		{
			std::vector<double> t = StandardTerms();
			double raw[] = { -0.006, -0.0055, -0.004, -0.002, 0.001, 0.004, 0.009, 0.012, 0.015 };
			std::vector<double> v(raw, raw + 9);
			NxMonotoneConvex mc;
			mc.FiEstimates(t, v);
			for(size_t i = 0; i < t.size(); ++i)
			{
				char buf[160];
				std::snprintf(buf, sizeof buf, "zero-crossing curve: r(t=%.4f) reproduces the pillar", t[i]);
				CheckClose(mc.Interpolant(t[i]), v[i], 1e-12, buf);
			}
		}
	});

	Run("The last interior node is bounded", []{
		Section("The last interior node is bounded");
		// Discrete forwards 1%, 2%, 3%, 0.2% at terms 1..4. With an interior
		// collar loop stopping at nbTerms-2, the node at t=3 kept
		// its unbounded value of 160 bp instead of 2*min(3%, 0.2%) = 40 bp, and the
		// final node then collapsed to 0 instead of 10 bp.
		{
			double tt[] = { 1, 2, 3, 4 };
			double fd[] = { 0.01, 0.02, 0.03, 0.002 };
			std::vector<double> t(tt, tt + 4), f(fd, fd + 4);
			NxMonotoneConvex mc;
			mc.FiEstimates(t, f, true);
			CheckClose(1e4 * mc.Forward(3.0), 40.0, 1e-6, "node forward at t=3 -- was 160 bp");
			CheckClose(1e4 * mc.Forward(4.0), 10.0, 1e-6, "node forward at t=4 -- was 0 bp");
		}
	});

	Run("NoCollar leaves a signed deviation curve alone", []{
		Section("NoCollar leaves a signed deviation curve alone");
		// NxOisShape::mDevZc is a deviation curve with small forwards of both signs
		// by construction. Under the sign-aware collar its nodes would be pinned to
		// zero wherever the forwards straddle zero, so the OIS shape asks for
		// NoCollar. A flat deviation must survive either way; a sign-changing one
		// must survive only under NoCollar.
		{
			std::vector<double> t = StandardTerms();
			double raw[] = { 0.0004, 0.0002, -0.0001, -0.0003, 0.0002, 0.0005, 0.0003, -0.0002, 0.0001 };
			std::vector<double> v(raw, raw + 9);

			NxMonotoneConvex plain;
			plain.FiEstimates(t, v, false, NxMonotoneConvex::NoCollar);
			for(size_t i = 0; i < t.size(); ++i)
			{
				char buf[160];
				std::snprintf(buf, sizeof buf, "NoCollar deviation curve: r(t=%.4f) reproduces the pillar", t[i]);
				CheckClose(plain.Interpolant(t[i]), v[i], 1e-12, buf);
			}

			// The two modes must agree whenever every discrete forward is positive,
			// which is what guarantees no regression on ordinary rate curves.
			std::vector<double> pv(t.size());
			for(size_t i = 0; i < t.size(); ++i) pv[i] = 0.02 + 0.001 * (double)i;
			NxMonotoneConvex collared, uncollared;
			collared.FiEstimates(t, pv, false, NxMonotoneConvex::SignAwareCollar);
			uncollared.FiEstimates(t, pv, false, NxMonotoneConvex::NoCollar);
			for(double x = 0.05; x < 10.0; x += 0.25)
			{
				char buf[160];
				std::snprintf(buf, sizeof buf, "rising positive curve: modes agree at t=%.2f", x);
				CheckClose(collared.Interpolant(x), uncollared.Interpolant(x), 1e-12, buf);
			}
		}
	});

	Run("The collar still bounds an upward-spiking positive curve", []{
		Section("The collar still bounds an upward-spiking positive curve");
		// Where the collar genuinely binds it must still bind, in the same
		// direction as before: a node forward cannot exceed twice the smaller of
		// its two adjacent discrete forwards.
		{
			double tt[] = { 1, 2, 3, 4, 5 };
			double fd[] = { 0.01, 0.01, 0.10, 0.01, 0.01 };
			std::vector<double> t(tt, tt + 5), f(fd, fd + 5);
			NxMonotoneConvex mc;
			mc.FiEstimates(t, f, true);
			// Node at t=2 sits between discrete forwards 1% and 10% -> bounded by 2%.
			Check(mc.Forward(2.0) <= 0.02 + 1e-12, "node at t=2 bounded by 2*min(1%,10%)");
			Check(mc.Forward(2.0) >= 0.0,          "node at t=2 stays non-negative");
			// Mirror it: the same shape with every sign flipped must be bounded the
			// other way, which is exactly what the old code could not express.
			double fdn[] = { -0.01, -0.01, -0.10, -0.01, -0.01 };
			std::vector<double> fn(fdn, fdn + 5);
			NxMonotoneConvex mn;
			mn.FiEstimates(t, fn, true);
			Check(mn.Forward(2.0) >= -0.02 - 1e-12, "mirrored: node at t=2 bounded by 2*max(-1%,-10%)");
			Check(mn.Forward(2.0) <= 0.0,           "mirrored: node at t=2 stays non-positive");
		}
	});

	Run("Beyond the last pillar the forward is flat at the last node", []{
		std::vector<double> t = StandardTerms();
		std::vector<double> v;
		for(std::size_t i = 0; i < t.size(); ++i) v.push_back(0.02 + 0.001 * double(i));
		NxMonotoneConvex mc;
		mc.FiEstimates(t, v);
		const double last = mc.Forward(10.0);
		CheckClose(mc.Forward(12.0), last, 1e-15, "Forward(12) is the t=10 node forward -- was 10.0, the term");
		CheckClose(mc.Forward(30.0), last, 1e-15, "and stays there");
		// It is the forward the zero-rate extrapolation implies: d(Z t)/dt.
		const double h = 1e-6, a = 15.0;
		const double num = (mc.Interpolant(a + h) * (a + h) - mc.Interpolant(a - h) * (a - h)) / (2 * h);
		CheckClose(mc.Forward(a), num, 1e-8, "consistent with Interpolant's extrapolation");
	});

	Run("A one-pillar curve is flat", []{
		NxMonotoneConvex mc;
		mc.FiEstimates(std::vector<double>(1, 2.0), std::vector<double>(1, 0.03));
		CheckClose(mc.Interpolant(0.5), 0.03, 1e-15, "Interpolant(0.5) -- was 3.56 %");
		CheckClose(mc.Interpolant(2.0), 0.03, 1e-15, "Interpolant at the pillar");
		CheckClose(mc.Interpolant(5.0), 0.03, 1e-15, "Interpolant beyond it");
		CheckClose(mc.Forward(0.0), 0.03, 1e-15, "Forward at 0");
		CheckClose(mc.Forward(1.0), 0.03, 1e-15, "Forward inside");
		CheckClose(mc.Forward(9.0), 0.03, 1e-15, "Forward beyond");
	});

	Run("Edge: a single pillar at t = 0 is flat, not an out-of-bounds read", []{
		NxMonotoneConvex mc;
		mc.FiEstimates(std::vector<double>(1, 0.0), std::vector<double>(1, 0.025));
		CheckClose(mc.Interpolant(0.0), 0.025, 1e-15, "Interpolant(0)");
		CheckClose(mc.Interpolant(3.0), 0.025, 1e-15, "Interpolant(3)");
		CheckClose(mc.Forward(3.0), 0.025, 1e-15, "Forward(3)");
	});

	Run("Recalibrating an interpolator leaves nothing from the first fit", []{
		std::vector<double> t = StandardTerms();
		std::vector<double> a(t.size(), 0.05), b;
		for(std::size_t i = 0; i < t.size(); ++i) b.push_back(0.01 + 0.002 * double(i));
		NxMonotoneConvex reused, fresh;
		reused.FiEstimates(t, a);
		reused.FiEstimates(std::vector<double>(1, 2.0), std::vector<double>(1, 0.03));
		CheckClose(reused.Interpolant(0.5), 0.03, 1e-15, "a 9-pillar fit then a 1-pillar fit: flat 3 %");
		reused.FiEstimates(t, b);
		fresh.FiEstimates(t, b);
		for(double x : { 0.0, 0.05, 0.7, 2.5, 9.0, 12.0 })
			CheckClose(reused.Interpolant(x), fresh.Interpolant(x), 1e-15, "same as a fresh fit");
	});

	Run("Failure: terms and values of different lengths are refused", []{
		NxMonotoneConvex mc;
		CheckThrows([&]{ mc.FiEstimates(std::vector<double>(2, 1.0), std::vector<double>(3, 0.01)); },
		            "same size", "two terms, three values");
	});

	return Report("hagan-west");
}
