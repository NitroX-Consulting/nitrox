#include "NX_IndexGlob_NxIndexGlob.h"
#include "NX_Error.h"

#include <memory>
#include <string>

namespace NitroX
{

	std::shared_ptr<NitroX::IndexGlob> NxIndexGlob::MakeCopy()const
	{
		std::shared_ptr<NitroX::NxIndexGlob> res;
		res = std::shared_ptr<NitroX::NxIndexGlob>(new NitroX::NxIndexGlob);
		*res = *this;
		//deep-copy what the pointers refer to
		int i;
		int nbCcyIndexes = this->ccyIndexesList.size();
		for(i=0;i<nbCcyIndexes;++i)
		{
			res->ccyIndexesList[i] = this->ccyIndexesList[i]->MakeCopy();
		}

		return res;
	}

	void NxIndexGlob::ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)
	{
		int i;
		int nbCcyIndexes = this->ccyIndexesList.size();
		for(i=0;i<nbCcyIndexes;++i)
		{
			this->ccyIndexesList[i]->ChangeShape(oldShape, newShape);
		}
	}


	NxIndexGlob::NxIndexGlob()
	{
		this->ccyIndexesList.resize(0);
	}

	std::string NxIndexGlob::InputType()const
	{
		return "NxIndexGlob";
	}

	void NxIndexGlob::AddCcyIndexes(std::shared_ptr<CcyIndexes> ccyIndexes)
	{
		std::string ccyIndexesCcy = ccyIndexes->Ccy();
		int i;
		int nbCcyIndexes = (int)this->ccyIndexesList.size();
		for(i=0;i<nbCcyIndexes;i++)
		{
			if(this->ccyIndexesList[i]->Ccy()==ccyIndexesCcy)
			{
				this->ccyIndexesList[i] = ccyIndexes;
				break;
			}
		}
		if(i>=nbCcyIndexes)
		{
			this->ccyIndexesList.push_back(ccyIndexes);
		}
	}

	std::shared_ptr<NitroX::CcyIndexes> NxIndexGlob::GetCcyIndexes(const std::string & ccy)const
	{
		int i;
		for(i=0;i<(int)this->ccyIndexesList.size();i++)
		{
			if(this->ccyIndexesList[i]->Ccy()==ccy)
			{
				return ccyIndexesList[i];
				break;
			}
		}
		// the currency is not in the list: raise
		std::string errMsg = "ERROR : No CcyIndexes object found for " + ccy;
		throw NitroX::Error(errMsg);
	}

	std::shared_ptr<DiscountLoc> NxIndexGlob::GetDiscountLoc(const std::string &ccy) const
	{
		return this->GetCcyIndexes(ccy)->GetDiscountLoc();
	}

	double NxIndexGlob::DiscountFactor(const NitroX::Date &toDate, const NitroX::Date &fromDate, const std::string &ccy) const
	{
		return GetDiscountLoc(ccy)->DiscountFactor(toDate, fromDate);
	}

	double NxIndexGlob::DiscountFactor(const NitroX::Date &date, const std::string &ccy) const
	{
		return GetDiscountLoc(ccy)->DiscountFactor(date);
	}


	std::shared_ptr<IndexLoc> NxIndexGlob::GetIndexLoc(const std::string & ccy, const std::string & indexName)const
	{
		return this->GetCcyIndexes(ccy)->GetIndexLoc(indexName);
	}
	
	double NxIndexGlob::IndexRate(const Date & fromDate, const Date & toDate, const std::string & ccy, const std::string & indexName, const std::string & basis)const
	{
		return this->GetIndexLoc(ccy, indexName)->IndexRate(fromDate, toDate, basis);
	}

	double NxIndexGlob::GetPastFixing(const Date & fixingDate, const std::string & ccy, const std::string & indexName)const
	{
		return this->GetIndexLoc(ccy, indexName)->GetPastFixing(fixingDate);
	}
}