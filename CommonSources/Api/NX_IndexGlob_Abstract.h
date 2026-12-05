#ifndef __NX_INDEXGLOB_ABSTRACT_H__
#define __NX_INDEXGLOB_ABSTRACT_H__

#include <string>
#include "NX_Error.h"
#include <memory>

#include "NX_DiscountGlob_Abstract.h"
#include "NX_CcyIndexes_Abstract.h"

namespace NitroX
{
	class Date;
	class IndexLoc;

	class IndexGlob: public DiscountGlob
	{
	public:
		virtual ~IndexGlob(){};
		virtual std::shared_ptr<NitroX::IndexGlob> MakeCopy()const=0;
		virtual void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)=0;

		virtual void AddCcyIndexes(std::shared_ptr<CcyIndexes>)=0;
		virtual std::shared_ptr<NitroX::CcyIndexes> GetCcyIndexes(const std::string & ccy)const=0;
		virtual std::shared_ptr<IndexLoc> GetIndexLoc(const std::string & ccy, const std::string & indexName)const=0;
		
		virtual double IndexRate(const Date & fromDate, const Date & toDate, const std::string & ccy, const std::string & indexName, const std::string & basis)const=0;
		virtual double GetPastFixing(const Date & fixingDate, const std::string & ccy, const std::string & indexName)const
			{
				throw NitroX::Error("Error : GetPastFixing not implemented.");
		};
	};
}

#endif /* __NX_INDEXGLOB_ABSTRACT_H__ */