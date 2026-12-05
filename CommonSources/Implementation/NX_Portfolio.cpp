#include "NX_Portfolio.h"
#include "NX_Error.h"
#include "NX_Swap_NxSwap.h"
#include "NX_IndexGlob_Abstract.h"
#include <memory>
#include <string>
#include <vector>

#include "Matrix.h"
#include "NX_RateTools.h"


namespace NitroX
{
		NxPortfolio::NxPortfolio(std::vector<std::shared_ptr<NxTrade>> trades, std::string name)
		{
			this->vpTrades = trades;
			this->mName = name;
		}

		NxWallet NxPortfolio::Pv(const IndexGlob & indexGlob,  const Date & pvDt)const
		{
			NxWallet res;
			int i;
			for(i=0;i<(int)this->vpTrades.size();++i)
			{
				res += vpTrades[i]->Pv(indexGlob, pvDt);
			}
			return res;
		}


		NxRiskResult NxPortfolio::CalcShapeRisk(std::shared_ptr<IndexGlob> revaIndexGlob , std::shared_ptr<NxShape> revaShape, const std::vector<std::string> & fraRiskTenors, const std::vector<std::string> & swapRiskTenors, char riskInterp, std::string indexName)const
		{

			const double epsi = RateTool::RATE_SENSI_BUMP;
			std::vector<NitroX::Date> dummyCustomStartDates(0);
			std::vector<NitroX::Date> dummyCustomEndDates(0);
			std::vector<double> dummyCustomQuotes(0);

			// copy indexGlob
			std::shared_ptr<IndexGlob> riskIndexGlob = revaIndexGlob->MakeCopy();
			
			// find the CcyIndexes that owns revaShape, so it can be modified
			std::string riskCcy = revaShape->Ccy();
			std::shared_ptr<NitroX::CcyIndexes> riskCcyIndexes = riskIndexGlob->GetCcyIndexes(riskCcy);

			std::shared_ptr<NxShape> riskShape = revaShape->MakeCopy();

			// quotes of the risk tenors on the revaluation curves:
			int i;
			int nbFraRiskTenors = fraRiskTenors.size();
			std::vector<double> fraRiskQuotes(0);
			std::vector<NxSwap> riskFras(0);
			for(i=0;i<nbFraRiskTenors;++i)
			{
				Date fraStart;
				std::string fraMat="";
				fraStart = Date::GetFraInfo(riskShape->StartDate(), fraRiskTenors[i], fraMat);
				NxSwap tmpFra;
				tmpFra.Init	(riskCcyIndexes->Ccy(), fraStart, fraMat, riskShape->HolidayCurrencies(), riskShape->RollRule(), 0.0, 'A', riskShape->CalibFloatBasis(), riskShape->CalibIndexName(),'A', riskShape->CalibFloatBasis());
				double tmpFraRiskQuote = tmpFra.CalcFixRate(*(revaIndexGlob), 0, revaShape->StartDate());
				fraRiskQuotes.push_back(tmpFraRiskQuote);
				tmpFra.Init	(riskCcyIndexes->Ccy(), fraStart, fraMat, riskShape->HolidayCurrencies(), riskShape->RollRule(), tmpFraRiskQuote, 'A', riskShape->CalibFloatBasis(), riskShape->CalibIndexName(),'A', riskShape->CalibFloatBasis(), false, 1000000);
				riskFras.push_back(tmpFra);
			}

			int nbSwapRiskTenors = swapRiskTenors.size();
			std::vector<double> swapRiskQuotes;
			std::vector<NxSwap> riskSwaps(0);

			Date valueDate = revaShape->StartDate();
			valueDate.ValueDate(revaShape->BizzDayRule());
			for(i=0;i<nbSwapRiskTenors;++i)
			{
				Date tmpMat = Date::GetFwdDate(valueDate, swapRiskTenors[i], riskShape->HolidayCurrencies());
				long tmpMatDays = tmpMat - valueDate;
				NxSwap tmpSwap;
				tmpSwap.Init(riskCcyIndexes->Ccy(),valueDate, swapRiskTenors[i], riskShape->HolidayCurrencies(), riskShape->RollRule(), 0.0, riskShape->CalibFixFreq(tmpMatDays),riskShape->CalibFixBasis(tmpMatDays), riskShape->CalibIndexName(), riskShape->CalibFloatFreq(tmpMatDays), riskShape->CalibFloatBasis());
				double tmpSwapRiskQuote = tmpSwap.CalcFixRate(*(revaIndexGlob), 0, revaShape->StartDate());
				swapRiskQuotes.push_back(tmpSwapRiskQuote);
				tmpSwap.Init(riskCcyIndexes->Ccy(),valueDate, swapRiskTenors[i], riskShape->HolidayCurrencies(), riskShape->RollRule(), tmpSwapRiskQuote, riskShape->CalibFixFreq(tmpMatDays),riskShape->CalibFixBasis(tmpMatDays), riskShape->CalibIndexName(), riskShape->CalibFloatFreq(tmpMatDays), riskShape->CalibFloatBasis(), false, 1000000);
				riskSwaps.push_back(tmpSwap);
			}

			// recalibrate the risk shape on the risk tenors and their quotes
			riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp);

			// recalibrate the forward spreads of every riskCcyIndexes index on this shape
			if(indexName=="")
			{
				riskCcyIndexes->RiskRecalibrate(riskShape, revaIndexGlob);
			}
			else
			{
				riskCcyIndexes->RiskRecalibrate(indexName, riskShape, revaIndexGlob);
			}

			// portfolio PVs on riskIndexGlob, bumping each riskShape input to get DV01s:

			NxRiskResult res;

			Date riskDate = riskShape->StartDate();
			double refPv = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
			
			for(i=0;i<nbFraRiskTenors;++i)
			{
				fraRiskQuotes[i] -= 0.5*epsi; // central difference: quote i down by epsi/2, then up
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp); // recalibrate the shape only
				double pvD = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				fraRiskQuotes[i] += epsi;
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp); // recalibrate the shape only
				double pvU = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				res.dv01.push_back((pvU-pvD)/(10000*epsi));
				res.gamma.push_back((pvU+pvD-2*refPv)/(1000000000*epsi*epsi));
				res.tenors.push_back(fraRiskTenors[i]);
				fraRiskQuotes[i] -= 0.5*epsi;
			}
			
			for(i=0;i<nbSwapRiskTenors;++i)
			{
				swapRiskQuotes[i] -= 0.5*epsi; // central difference: quote i down by epsi/2, then up
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp); // recalibrate the shape only
				double pvD = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				swapRiskQuotes[i] += epsi;
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp); // recalibrate the shape only
				double pvU = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				res.dv01.push_back((pvU-pvD)/(10000*epsi));
				res.gamma.push_back((pvU+pvD-2*refPv)/(1000000000*epsi*epsi));
				res.tenors.push_back(swapRiskTenors[i]);
				swapRiskQuotes[i] -= 0.5*epsi;
			}
			
			// the DV01 matrix is built separately from the portfolio DV01s

			// undo the last bump
			riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp);

			if(indexName!="")
			{
				riskCcyIndexes->RiskRecalibrate(riskShape->CalibIndexName(), riskShape, revaIndexGlob);
			}

			SquareMatrix dv01matrix(nbFraRiskTenors+nbSwapRiskTenors);
			
			std::vector<double> fraRefPv(nbFraRiskTenors);
			std::vector<double> fraPvD(nbFraRiskTenors);
			std::vector<double> fraPvU(nbFraRiskTenors);
			for(i=0;i<nbFraRiskTenors;++i)
			{
				fraRefPv[i]=(riskFras[i].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
			}

			std::vector<double> swapRefPv(nbSwapRiskTenors);
			std::vector<double> swapPvD(nbSwapRiskTenors);
			std::vector<double> swapPvU(nbSwapRiskTenors);
			for(i=0;i<nbSwapRiskTenors;++i)
			{
				swapRefPv[i]=(riskSwaps[i].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
			}

			for(i=0;i<nbFraRiskTenors;++i)
			{
				fraRiskQuotes[i] -= 0.5*epsi; // central difference: quote i down by epsi/2, then up
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp); 
				int j;
				for(j=0;j<nbFraRiskTenors;++j)
				{
					fraPvD[j] = (riskFras[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				}
				for(j=0;j<nbSwapRiskTenors;++j)
				{
					swapPvD[j] = (riskSwaps[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				}
				fraRiskQuotes[i] += epsi;
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp);
				for(j=0;j<nbFraRiskTenors;++j)
				{
					fraPvU[j] = (riskFras[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
					dv01matrix.writeVal(i,j,(fraPvU[j]-fraPvD[j])/(10000*epsi));
				}
				for(j=0;j<nbSwapRiskTenors;++j)
				{
					swapPvU[j] = (riskSwaps[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
					dv01matrix.writeVal(i,j+nbFraRiskTenors,(swapPvU[j]-swapPvD[j])/(10000*epsi));
				}
				fraRiskQuotes[i] -= 0.5*epsi;
			}
			
			for(i=0;i<nbSwapRiskTenors;++i)
			{
				swapRiskQuotes[i] -= 0.5*epsi; 
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp); 
				int j;
				for(j=0;j<nbFraRiskTenors;++j)
				{
					fraPvD[j] = (riskFras[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				}
				for(j=0;j<nbSwapRiskTenors;++j)
				{
					swapPvD[j] = (riskSwaps[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				}
				swapRiskQuotes[i] += epsi;
				riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, dummyCustomStartDates, dummyCustomEndDates, dummyCustomQuotes, riskInterp); 
				for(j=0;j<nbFraRiskTenors;++j)
				{
					fraPvU[j] = (riskFras[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
					dv01matrix.writeVal(i+nbFraRiskTenors, j, (fraPvU[j]-fraPvD[j])/(10000*epsi));
				}
				for(j=0;j<nbSwapRiskTenors;++j)
				{
					swapPvU[j] = (riskSwaps[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
					dv01matrix.writeVal(i+nbFraRiskTenors, j+nbFraRiskTenors, (swapPvU[j]-swapPvD[j])/(10000*epsi));
				}
				swapRiskQuotes[i] -= 0.5*epsi; 
			}

			res.hedge.resize(res.tenors.size(),0.0);
			res.dv01Matrix = dv01matrix;
			if((res.hedgeOk=dv01matrix.invert()))
			{
				res.hedge = dv01matrix * res.dv01;
			}

			return res;
		}
	
		NxCcyRiskResult NxPortfolio::CalcCcyRisk(std::shared_ptr<IndexGlob> revaIndexGlob, std::shared_ptr<NxShape> revaShape, const std::vector<std::string> & fraRiskTenors, const std::vector<std::string> & swapRiskTenors, const std::vector<NitroX::Date> & customDtTenors, char riskInterp)const
		{
			const double epsi = RateTool::RATE_SENSI_BUMP;

			// copy indexGlob
			std::shared_ptr<IndexGlob> riskIndexGlob = revaIndexGlob->MakeCopy();
			
			// find the CcyIndexes that owns revaShape, so it can be modified
			std::string riskCcy = revaShape->Ccy();
			std::shared_ptr<NitroX::CcyIndexes> riskCcyIndexes = riskIndexGlob->GetCcyIndexes(riskCcy);

			std::shared_ptr<NxShape> riskShape = revaShape->MakeCopy();

			// quotes of the risk tenors on the revaluation curves:
			int i;

			std::vector<NxSwap> riskInstruments(0);
			std::vector<std::string> riskTenors(0);

			int nbCustomDtTenors = customDtTenors.size();
			if(nbCustomDtTenors==1)
			{
				std::string errMsg="The number of custom dates for risk has to be either 0 or greater than 2.";
				throw NitroX::Error(errMsg);
			}

			std::vector<Date> customStartDates(0);
			std::vector<Date> customEndDates(0);
			std::vector<double> customDtRiskQuotes(0);
			for(i=0;i<nbCustomDtTenors-1;++i)
			{
				customStartDates.push_back(customDtTenors[i]);
				customEndDates.push_back(customDtTenors[i+1]);
				long tmpMatDays = customDtTenors[i+1] - customDtTenors[i];
				NxSwap tmpSwap;
				tmpSwap.Init(riskCcyIndexes->Ccy(),customDtTenors[i],customDtTenors[i+1], riskShape->HolidayCurrencies(), riskShape->RollRule(), 0.0, riskShape->CalibFixFreq(tmpMatDays),riskShape->CalibFixBasis(tmpMatDays), riskShape->CalibIndexName(), riskShape->CalibFloatFreq(tmpMatDays), riskShape->CalibFloatBasis());
				double tmpSwapRiskQuote = tmpSwap.CalcFixRate(*(revaIndexGlob), 0, revaShape->StartDate());
				customDtRiskQuotes.push_back(tmpSwapRiskQuote);
				tmpSwap.Init(riskCcyIndexes->Ccy(),customDtTenors[i],customDtTenors[i+1], riskShape->HolidayCurrencies(), riskShape->RollRule(), tmpSwapRiskQuote, riskShape->CalibFixFreq(tmpMatDays),riskShape->CalibFixBasis(tmpMatDays), riskShape->CalibIndexName(), riskShape->CalibFloatFreq(tmpMatDays), riskShape->CalibFloatBasis(), false, 1000000);
				riskInstruments.push_back(tmpSwap);
				std::string tmpDisplayTenor = StringTool::intToString(customDtTenors[i].Day());
				tmpDisplayTenor += "/";
				tmpDisplayTenor += StringTool::intToString(customDtTenors[i].Month());
				tmpDisplayTenor += "->";
				tmpDisplayTenor += StringTool::intToString(customDtTenors[i+1].Day());
				tmpDisplayTenor += "/";
				tmpDisplayTenor += StringTool::intToString(customDtTenors[i+1].Month());
				tmpDisplayTenor += "/";
				tmpDisplayTenor += StringTool::intToString(customDtTenors[i+1].Year());
				riskTenors.push_back(tmpDisplayTenor);
			}

			int nbFraRiskTenors = fraRiskTenors.size();
			std::vector<double> fraRiskQuotes(0);
			for(i=0;i<nbFraRiskTenors;++i)
			{
				Date fraStart;
				std::string fraMat="";
				fraStart = Date::GetFraInfo(riskShape->StartDate(), fraRiskTenors[i], fraMat);
				NxSwap tmpFra;
				tmpFra.Init	(riskCcyIndexes->Ccy(), fraStart, fraMat, riskShape->HolidayCurrencies(), riskShape->RollRule(), 0.0, 'A', riskShape->CalibFloatBasis(), riskShape->CalibIndexName(),'A', riskShape->CalibFloatBasis());
				double tmpFraRiskQuote = tmpFra.CalcFixRate(*(revaIndexGlob), 0, revaShape->StartDate());
				fraRiskQuotes.push_back(tmpFraRiskQuote);
				tmpFra.Init	(riskCcyIndexes->Ccy(), fraStart, fraMat, riskShape->HolidayCurrencies(), riskShape->RollRule(), tmpFraRiskQuote, 'A', riskShape->CalibFloatBasis(), riskShape->CalibIndexName(),'A', riskShape->CalibFloatBasis(), false, 1000000);
				riskInstruments.push_back(tmpFra);
				riskTenors.push_back(fraRiskTenors[i]);
			}

			int nbSwapRiskTenors = swapRiskTenors.size();
			std::vector<double> swapRiskQuotes(0);
			
			Date valueDate = revaShape->StartDate();
			valueDate.ValueDate(revaShape->BizzDayRule());
			for(i=0;i<nbSwapRiskTenors;++i)
			{
				Date tmpMat = Date::GetFwdDate(valueDate, swapRiskTenors[i], riskShape->HolidayCurrencies());
				long tmpMatDays = tmpMat - valueDate;
				NxSwap tmpSwap;
				tmpSwap.Init(riskCcyIndexes->Ccy(),valueDate, swapRiskTenors[i], riskShape->HolidayCurrencies(), riskShape->RollRule(), 0.0, riskShape->CalibFixFreq(tmpMatDays),riskShape->CalibFixBasis(tmpMatDays), riskShape->CalibIndexName(), riskShape->CalibFloatFreq(tmpMatDays), riskShape->CalibFloatBasis());
				double tmpSwapRiskQuote = tmpSwap.CalcFixRate(*(revaIndexGlob), 0, revaShape->StartDate());
				swapRiskQuotes.push_back(tmpSwapRiskQuote);
				tmpSwap.Init(riskCcyIndexes->Ccy(),valueDate, swapRiskTenors[i], riskShape->HolidayCurrencies(), riskShape->RollRule(), tmpSwapRiskQuote, riskShape->CalibFixFreq(tmpMatDays),riskShape->CalibFixBasis(tmpMatDays), riskShape->CalibIndexName(), riskShape->CalibFloatFreq(tmpMatDays), riskShape->CalibFloatBasis(), false, 1000000);
				riskInstruments.push_back(tmpSwap);
				riskTenors.push_back(swapRiskTenors[i]);
			}


			// recalibrate the risk shape on the risk tenors and their quotes
			riskShape->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes,customStartDates, customEndDates, customDtRiskQuotes, riskInterp);
			
			// recalibrate the forward spreads of every riskCcyIndexes index on this shape
			riskCcyIndexes->RiskRecalibrate(riskShape, revaIndexGlob);

			// build the vectors of bumped shapes
			std::vector<std::shared_ptr<NxShape>> bumpedShapesD(0);
			std::vector<std::shared_ptr<NxShape>> bumpedShapesU(0);

			for(i=0;i<(int)customStartDates.size();++i)
			{
				std::shared_ptr<NxShape> bumpedShapeD = riskShape->MakeCopy();
				customDtRiskQuotes[i] -= 0.5*epsi; // central difference: quote i down by epsi/2, then up
				bumpedShapeD->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, customStartDates, customEndDates, customDtRiskQuotes, riskInterp); // recalibrate the shape only
				bumpedShapesD.push_back(bumpedShapeD);
				customDtRiskQuotes[i] += epsi;
				std::shared_ptr<NxShape> bumpedShapeU = riskShape->MakeCopy();
				bumpedShapeU->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, customStartDates, customEndDates, customDtRiskQuotes, riskInterp); // recalibrate the shape only
				bumpedShapesU.push_back(bumpedShapeU);
				customDtRiskQuotes[i] -= 0.5*epsi;
			}

			for(i=0;i<nbFraRiskTenors;++i)
			{
				std::shared_ptr<NxShape> bumpedShapeD = riskShape->MakeCopy();
				fraRiskQuotes[i] -= 0.5*epsi; // central difference: quote i down by epsi/2, then up
				bumpedShapeD->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, customStartDates, customEndDates, customDtRiskQuotes,  riskInterp); // recalibrate the shape only
				bumpedShapesD.push_back(bumpedShapeD);
				fraRiskQuotes[i] += epsi;
				std::shared_ptr<NxShape> bumpedShapeU = riskShape->MakeCopy();
				bumpedShapeU->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, customStartDates, customEndDates, customDtRiskQuotes, riskInterp); // recalibrate the shape only
				bumpedShapesU.push_back(bumpedShapeU);
				fraRiskQuotes[i] -= 0.5*epsi;
			}
			for(i=0;i<nbSwapRiskTenors;++i)
			{
				std::shared_ptr<NxShape> bumpedShapeD = riskShape->MakeCopy();
				swapRiskQuotes[i] -= 0.5*epsi; // central difference: quote i down by epsi/2, then up
				bumpedShapeD->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, customStartDates, customEndDates, customDtRiskQuotes, riskInterp); // recalibrate the shape only
				bumpedShapesD.push_back(bumpedShapeD);
				swapRiskQuotes[i] += epsi;
				std::shared_ptr<NxShape> bumpedShapeU = riskShape->MakeCopy();
				bumpedShapeU->RiskRecalibrate(fraRiskTenors, fraRiskQuotes, swapRiskTenors, swapRiskQuotes, customStartDates, customEndDates, customDtRiskQuotes, riskInterp); // recalibrate the shape only
				bumpedShapesU.push_back(bumpedShapeU);
				swapRiskQuotes[i] -= 0.5*epsi;
			}

			// All recalibration is done: compute DV01s by swapping the bumped shapes in where they belong

			NxCcyRiskResult res;
			res.ccy=riskCcy;
			
			std::vector<std::string> indexNames(0);
			indexNames.push_back("");
			indexNames.push_back("CASH");
			for(i=0;i<riskCcyIndexes->NbIndexLoc();++i)
			{
				indexNames.push_back(riskCcyIndexes->IndexName(i));
			}

			int k;
			for(k=0;k<(int)indexNames.size();++k)
			{
				// one bumped shape per risk tenor
				int nbBumps = bumpedShapesD.size();

				Date riskDate = riskShape->StartDate();
				double refPv = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				NxRiskResult indexRes;
				indexRes.index=indexNames[k];
				for(i=0;i<nbBumps;++i)
				{
					riskCcyIndexes->RiskChangeShape(bumpedShapesD[i], indexRes.index);
					double pvD = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);

					riskCcyIndexes->RiskChangeShape(bumpedShapesU[i], indexRes.index);
					double pvU = (this->Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);

					indexRes.dv01.push_back((pvU-pvD)/(10000*epsi));
					indexRes.gamma.push_back((pvU+pvD-2*refPv)/(1000000000*epsi*epsi));
					indexRes.tenors.push_back(riskTenors[i]);
					indexRes.tenorMat.push_back(riskInstruments[i].EndDate());
				}
				// restore the risk shape
				riskCcyIndexes->RiskChangeShape(riskShape);

				// the DV01 matrix is built separately from the portfolio DV01s

				SquareMatrix dv01matrix(nbBumps);
			
				std::vector<double> riskTenorsRefPv(nbBumps);
				std::vector<double> riskTenorsPvD(nbBumps);
				std::vector<double> riskTenorsPvU(nbBumps);
				for(i=0;i<nbBumps;++i)
				{
					 riskTenorsRefPv[i]=(riskInstruments[i].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
				}
				std::string matrixIndexName = "";
				if(indexNames[k]!="")
				{
					matrixIndexName = riskShape->CalibIndexName();
				}

				for(i=0;i<nbBumps;++i)
				{
					riskCcyIndexes->RiskChangeShape(bumpedShapesD[i], matrixIndexName);
					int j;
					for(j=0;j<nbBumps;++j)
					{
						riskTenorsPvD[j] = (riskInstruments[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
					}
					riskCcyIndexes->RiskChangeShape(bumpedShapesU[i], matrixIndexName);
					for(j=0;j<nbBumps;++j)
					{
						riskTenorsPvU[j] = (riskInstruments[j].Pv(*(riskIndexGlob), riskDate)).Amount(riskCcy);
						dv01matrix.writeVal(i,j,(riskTenorsPvU[j]-riskTenorsPvD[j])/(10000*epsi));
					}
				}
			
				indexRes.hedge.resize(indexRes.tenors.size(),0.0);
				indexRes.dv01Matrix = dv01matrix;
				if((indexRes.hedgeOk=dv01matrix.invert()))
				{
					indexRes.hedge = dv01matrix * indexRes.dv01;
				}
				if(indexRes.index=="")indexRes.index="GLOBAL";
				indexRes.Sort();
				res.vRisk.push_back(indexRes);
			}
			return res;
		}


		// shape risk for cds and bonds portfolios.

		
}