#ifndef __NX_CCYINDEXES_NXCCYINDEXES_H__
#define __NX_CCYINDEXES_NXCCYINDEXES_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_CcyIndexes_Abstract.h"
#include "NX_IndexLoc_Abstract.h"
#include "NX_DiscountGlob_NxDiscountGlob.h"

namespace NitroX
{
	class Date;
	class IndexLoc;
	
	class NxCcyIndexes: public CcyIndexes
	{
	private:
		std::shared_ptr<NitroX::DiscountLoc> discountLoc;
		std::vector<std::shared_ptr<NitroX::IndexLoc>> indexLocList;

	public:
		NxCcyIndexes();

		// madatory implementation of the pure virtual functions declared in PricerInputs abstract class :
		std::string InputType()const;

		// madatory implementation of the pure virtual functions declared in DiscountLoc abstract class :
		const std::string & Ccy()const;

		// madatory implementation of the pure virtual functions declared in CcyIndexes abstract class :
		void SetDiscountLoc(std::shared_ptr<DiscountLoc>);
		void ChangeDiscountLoc(std::shared_ptr<DiscountLoc>);	//Note: this deliberately allows the discount curve to differ from the one the indexes were calibrated on
		std::shared_ptr<DiscountLoc> GetDiscountLoc()const;
		
		const Date& StartDate()const;
		double DiscountFactor(const Date & date)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate)const;

		// madatory implementation of the pure virtual functions declared in IndexGlob abstract class :
		
		void AddIndexLoc(std::shared_ptr<IndexLoc>);
		std::shared_ptr<IndexLoc> GetIndexLoc(const std::string & indexName)const;
		
		double IndexRate(const Date & fromDate, const Date & toDate, const std::string & indexName, const std::string & basis)const;

		// specific manipulation functions for the risk
		std::shared_ptr<NitroX::CcyIndexes> MakeCopy()const;
		void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape);
		void RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape, std::shared_ptr<NitroX::IndexGlob> revaIndexGlob);	//recalibrates every indexLoc's forward spreads onto a new shape
		void RiskRecalibrate(const std::string &indexName, std::shared_ptr<NitroX::NxShape> newShape, std::shared_ptr<NitroX::IndexGlob> revaIndexGlob);	//recalibrates one indexLoc's forward spreads onto a new shape, leaving the funding shape and the other indexLocs alone
		void RiskChangeShape(std::shared_ptr<NitroX::NxShape> newShape, const std::string &indexName="");

		int NbIndexLoc()const
		{
			return indexLocList.size();
		};

		std::string IndexName(int i)const
		{
			return indexLocList[i]->IndexName();
		};
	};
}

#endif /* __NX_CCYINDEXES_NXCCYINDEXES_H__ */