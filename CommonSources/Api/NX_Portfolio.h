#ifndef __NX_PORTFOLIO_H__
#define __NX_PORTFOLIO_H__

#include <string>
#include <vector>
#include <memory>
#include <algorithm>

#include "NX_Trade.h"
#include "Matrix.h"
#include "NX_Swap_NxSwap.h"

namespace NitroX
{
	class NxRiskResult
	{
	public:

		std::string index;
		std::vector<std::string> tenors;
		std::vector<NitroX::Date> tenorMat;
		std::vector<double> dv01;
		std::vector<double> hedge;
		std::vector<double> gamma;
		SquareMatrix dv01Matrix;
		bool hedgeOk;

		NxRiskResult()
		{
			index="";
			tenors.resize(0);
			dv01.resize(0);
			hedge.resize(0);
			hedgeOk=false;
			gamma.resize(0);
		}

		// Orders every per-tenor result by increasing tenor maturity.
		// Reason: dv01Matrix must be permuted too, otherwise its rows and
		// columns stop matching the tenors printed beside them whenever the
		// risk tenors did not arrive in maturity order.
		// dv01Matrix(i,j) is the PV change of risk instrument j under bump i, both
		// indexed by tenor, so it takes the same permutation on rows and columns.
		// A stable sort keeps the input order between equal maturities.
		void Sort()
		{
			const int nbLines = (int)tenors.size();
			std::vector<int> order(nbLines);
			for(int i=0;i<nbLines;++i)order[i] = i;
			std::stable_sort(order.begin(), order.end(),
				[this](int a, int b){ return this->tenorMat[a] < this->tenorMat[b]; });

			std::vector<NitroX::Date> sortedMat(nbLines);
			std::vector<std::string> sortedTenors(nbLines);
			std::vector<double> sortedDv01(nbLines), sortedHedge(nbLines), sortedGamma(nbLines);
			for(int i=0;i<nbLines;++i)
			{
				sortedMat[i] = tenorMat[order[i]];
				sortedTenors[i] = tenors[order[i]];
				sortedDv01[i] = dv01[order[i]];
				sortedHedge[i] = hedge[order[i]];
				sortedGamma[i] = gamma[order[i]];
			}
			tenorMat.swap(sortedMat);
			tenors.swap(sortedTenors);
			dv01.swap(sortedDv01);
			hedge.swap(sortedHedge);
			gamma.swap(sortedGamma);

			if(dv01Matrix.size() == nbLines)
			{
				SquareMatrix sortedMatrix(nbLines);
				for(int i=0;i<nbLines;++i)
					for(int j=0;j<nbLines;++j)
						sortedMatrix.writeVal(i, j, dv01Matrix.readVal(order[i], order[j]));
				dv01Matrix = sortedMatrix;
			}
		};
	};

	class NxCcyRiskResult
	{
	public:
		std::string ccy;
		std::vector<NxRiskResult> vRisk;
		
		NxCcyRiskResult()
		{
			ccy="";
			vRisk.resize(0);
		}
	};

	class NxPortfolio
	{
	private:
		std::vector<std::shared_ptr<NxTrade>> vpTrades;
		std::string mName;

	public:
		NxPortfolio(std::vector<std::shared_ptr<NxTrade>> trades, std::string name);
		const std::vector<std::shared_ptr<NxTrade>> & Trades()const { return vpTrades; }
		const std::string & Name()const { return mName; }

		NxWallet Pv(const IndexGlob & indexGlob,  const Date & pvDt)const;

		// risk for swaps portfolios
		NxRiskResult CalcShapeRisk(std::shared_ptr<IndexGlob> revaIndexGlob, std::shared_ptr<NxShape> revaShape, const std::vector<std::string> & fraRiskTenors, const std::vector<std::string> & swapRiskTenors, char riskInterp, std::string indexName="")const;
		NxCcyRiskResult CalcCcyRisk(std::shared_ptr<IndexGlob> revaIndexGlob, std::shared_ptr<NxShape> revaShape, const std::vector<std::string> & fraRiskTenors, const std::vector<std::string> & swapRiskTenors, const std::vector<NitroX::Date> & customDtTenors, char riskInterp)const;

		// Credit pricing and risk (CDS curve) are free functions in NX_PortfolioCredit.h.
	};
}

#endif /* __NX_PORTFOLIO_H__ */