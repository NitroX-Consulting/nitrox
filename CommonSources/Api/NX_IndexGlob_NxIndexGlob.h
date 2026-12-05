#ifndef __NX_INDEXGLOB_NXINDEXGLOB_H__
#define __NX_INDEXGLOB_NXINDEXGLOB_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_IndexGlob_Abstract.h"
#include "NX_IndexLoc_Abstract.h"
#include "NX_CcyIndexes_Abstract.h"

namespace NitroX
{
	class Date;
	class IndexLoc;
	
	class NxIndexGlob: public IndexGlob
	{
	private:
		std::vector<std::shared_ptr<NitroX::CcyIndexes>> ccyIndexesList;

	public:
		NxIndexGlob();
		std::shared_ptr<NitroX::IndexGlob> MakeCopy()const;
		void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape);

		// madatory implementation of the pure virtual functions declared in PricerInputs abstract class :
		std::string InputType()const;

		// madatory implementation of the pure virtual functions declared in DiscountGlob abstract class :

		std::shared_ptr<DiscountLoc> GetDiscountLoc(const std::string & ccy)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate, const std::string & ccy)const;
		double DiscountFactor(const Date & date, const std::string & ccy)const;

		// madatory implementation of the pure virtual functions declared in IndexGlob abstract class :

		void AddCcyIndexes(std::shared_ptr<CcyIndexes>);
		std::shared_ptr<NitroX::CcyIndexes> GetCcyIndexes(const std::string & ccy)const;

		std::shared_ptr<IndexLoc> GetIndexLoc(const std::string & ccy, const std::string & indexName)const;
		double IndexRate(const Date & fromDate, const Date & toDate, const std::string & ccy, const std::string & indexName, const std::string & basis)const;
		double GetPastFixing(const Date & fixingDate, const std::string & ccy, const std::string & indexName)const;
	};
}

#endif /* __NX_INDEXGLOB_NXINDEXGLOB_H__ */