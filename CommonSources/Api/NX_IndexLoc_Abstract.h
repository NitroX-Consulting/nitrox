#ifndef __NX_INDEXLOC_ABSTRACT_H__
#define __NX_INDEXLOC_ABSTRACT_H__

#include <string>
#include "NX_Error.h"
#include <memory>

#include "NX_DiscountLoc_Abstract.h"
#include "NX_IndexGlob_Abstract.h"

namespace NitroX
{
	class IndexLoc: public DiscountLoc
	{
	protected:
		std::shared_ptr<NitroX::DiscountLoc> pFunding;

	public:
		virtual ~IndexLoc(){};
		virtual std::shared_ptr<NitroX::IndexLoc> MakeCopy()const=0; 
		virtual std::shared_ptr<NitroX::DiscountLoc> MakeDuplicate()const
			{
				return this->MakeCopy();
		};
		
		virtual const std::string & IndexName()const=0;
		virtual double IndexRate(const Date & fromDate, const Date & toDate, const std::string & basis)const=0;
		virtual double GetPastFixing(const Date & fixingDate)const
		{
			throw NitroX::Error("Error : GetPastFixing not defined for this indexLoc.");
			return 0.0;
		};
		const std::shared_ptr<NitroX::DiscountLoc> GetFundingPtr()const;
		void ChangeFundingPtr(std::shared_ptr<NitroX::DiscountLoc> newFundingPtr);

		virtual void RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape, const IndexGlob & revaIndexGlob){};	//recalibrates the forward spreads onto a new shape
		virtual void RiskChangeShape(std::shared_ptr<NitroX::NxShape> newShape){};

		virtual void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)=0;
	};
}

#endif /* __NX_INDEXLOC_ABSTRACT_H__ */