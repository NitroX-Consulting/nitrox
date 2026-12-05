#ifndef __NX_CCYINDEXES_ABSTRACT_H__
#define __NX_CCYINDEXES_ABSTRACT_H__

#include <string>
#include "NX_Error.h"
#include <memory>

#include "NX_DiscountLoc_Abstract.h"

namespace NitroX
{
	class Date;
	class IndexLoc;
	class IndexGlob;

	class CcyIndexes: public DiscountLoc
	{
	public:
		virtual ~CcyIndexes(){};
		virtual std::shared_ptr<NitroX::CcyIndexes> MakeCopy()const=0;
		virtual std::shared_ptr<NitroX::DiscountLoc> MakeDuplicate()const
			{
				return this->MakeCopy();
		};
		virtual void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)=0;
		virtual void RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape, std::shared_ptr<NitroX::IndexGlob> revaIndexGlob)=0;	//recalibrates every indexLoc's forward spreads onto a new shape
		virtual void RiskRecalibrate(const std::string &indexName, std::shared_ptr<NitroX::NxShape> newShape, std::shared_ptr<NitroX::IndexGlob> revaIndexGlob)=0;	//recalibrates one indexLoc's forward spreads onto a new shape, leaving the funding shape and the other indexLocs alone
		virtual void RiskChangeShape(std::shared_ptr<NitroX::NxShape> newShape, const std::string &indexName=""){};

		virtual void SetDiscountLoc(std::shared_ptr<DiscountLoc>)=0;
		virtual void ChangeDiscountLoc(std::shared_ptr<DiscountLoc>)=0;
		virtual void AddIndexLoc(std::shared_ptr<IndexLoc>)=0;
		virtual std::shared_ptr<DiscountLoc> GetDiscountLoc()const=0;
		virtual std::shared_ptr<IndexLoc> GetIndexLoc(const std::string & indexName)const=0;
		virtual int NbIndexLoc()const=0;
		virtual std::string IndexName(int i)const=0;
		
		virtual double IndexRate(const Date & fromDate, const Date & toDate, const std::string & indexName, const std::string & basis)const=0;
		std::shared_ptr<NitroX::NxShape> GetShape(){throw NitroX::Error("Error : GetShape() does not make sense in CcyIndexes") ;};
	};
}

#endif /* __NX_CCYINDEXES_ABSTRACT_H__ */