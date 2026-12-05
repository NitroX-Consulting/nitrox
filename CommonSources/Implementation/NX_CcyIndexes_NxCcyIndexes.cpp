#include "NX_CcyIndexes_NxCcyIndexes.h"
#include "NX_Error.h"

#include <memory>
#include <string>


namespace NitroX
{

	std::shared_ptr<NitroX::CcyIndexes> NxCcyIndexes::MakeCopy()const
	{
		std::shared_ptr<NitroX::NxCcyIndexes> res;
		res = std::shared_ptr<NitroX::NxCcyIndexes>(new NitroX::NxCcyIndexes);
		*res = *this;

		res->discountLoc = this->discountLoc->MakeDuplicate();
		int i;
		int nbIndexLoc = (int)this->indexLocList.size();
		for(i=0;i<nbIndexLoc;i++)
		{
			res->indexLocList[i] = this->indexLocList[i]->MakeCopy();
		}	

		return res;
	}

	void NxCcyIndexes::ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)
	{
		this->discountLoc->ChangeShape(oldShape, newShape);

		int i;
		int nbIndexLoc = (int)this->indexLocList.size();
		for(i=0;i<nbIndexLoc;i++)
		{
			this->indexLocList[i]->ChangeShape(oldShape, newShape);
			this->indexLocList[i]->ChangeFundingPtr(this->discountLoc);
		}		
	}

	void NxCcyIndexes::RiskChangeShape(std::shared_ptr<NitroX::NxShape> newShape, const std::string &indexName)
	{
		int i;
		int nbIndexLoc = (int)this->indexLocList.size();

		if(indexName=="")
		{
			this->discountLoc->RiskChangeShape(newShape);
			for(i=0;i<nbIndexLoc;i++)
			{
				this->indexLocList[i]->ChangeFundingPtr(this->discountLoc);
				this->indexLocList[i]->RiskChangeShape(newShape);
			}
		}
		else
		{
			if(indexName=="CASH")
			{
				this->discountLoc->RiskChangeShape(newShape);
				for(i=0;i<nbIndexLoc;i++)
				{
					this->indexLocList[i]->ChangeFundingPtr(this->discountLoc);
				}
			}
			else
			{
				bool found=false;
				for(i=0;i<nbIndexLoc;i++)
				{
					if(this->indexLocList[i]->IndexName()==indexName)
					{
						this->indexLocList[i]->RiskChangeShape(newShape);
						found = true;
						break;
					}
				}
				if(!found)
				{
					std::string errMsg = "Error : "+indexName+" not found in NxCcyIndexes::RiskRecalibrate.";
					throw NitroX::Error(errMsg);
				}
			}
		}

		

	}
	void NxCcyIndexes::RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape, std::shared_ptr<NitroX::IndexGlob> revaIndexGlob)
	{

		this->discountLoc->RiskRecalibrate(newShape);
		int i;
		int nbIndexLoc = (int)this->indexLocList.size();

		for(i=0;i<nbIndexLoc;i++)
		{
			this->indexLocList[i]->ChangeFundingPtr(this->discountLoc);
			this->indexLocList[i]->RiskRecalibrate(newShape, *(revaIndexGlob));
		}

	}

	void NxCcyIndexes::RiskRecalibrate(const std::string &indexName,std::shared_ptr<NitroX::NxShape> newShape, std::shared_ptr<NitroX::IndexGlob> revaIndexGlob)
	{
		int i;
		int nbIndexLoc = (int)this->indexLocList.size();
		if(indexName=="CASH")
		{
			this->discountLoc->RiskRecalibrate(newShape);
			for(i=0;i<nbIndexLoc;i++)
			{
				this->indexLocList[i]->ChangeFundingPtr(this->discountLoc);
			}
		}
		else
		{
			bool found=false;
			for(i=0;i<nbIndexLoc;i++)
			{
				if(this->indexLocList[i]->IndexName()==indexName)
				{
					this->indexLocList[i]->RiskRecalibrate(newShape, *(revaIndexGlob));
					found = true;
					break;
				}
			}
			if(!found)
			{
				std::string errMsg = "Error : "+indexName+" not found in NxCcyIndexes::RiskRecalibrate.";
				throw NitroX::Error(errMsg);
			}
		}
	}


	NxCcyIndexes::NxCcyIndexes()
	{
		this->indexLocList.resize(0);
	}

	std::string NxCcyIndexes::InputType() const
	{
		return "NxCcyIndexes";
	}

	void NxCcyIndexes::SetDiscountLoc(std::shared_ptr<DiscountLoc> discLoc)
	{
		this->discountLoc=discLoc;
	}

	void NxCcyIndexes::ChangeDiscountLoc(std::shared_ptr<DiscountLoc> discLoc)
	{
		this->discountLoc=discLoc;
		
		int i;
		int nbIndexLoc = (int)this->indexLocList.size();
		for(i=0;i<nbIndexLoc;i++)
		{
			this->indexLocList[i] = this->indexLocList[i]->MakeCopy();
			this->indexLocList[i]->ChangeFundingPtr(discLoc);
		}
	}

	std::shared_ptr<DiscountLoc> NxCcyIndexes::GetDiscountLoc() const
	{	
		if(this->discountLoc.get()==0)
		{
			std::string errMsg = "Error : NxCcyIndexes::GetDiscountLoc() : no discount curve defined.";
			throw NitroX::Error(errMsg);
		}
		return this->discountLoc;
	}

	const std::string & NxCcyIndexes::Ccy()const
	{
		return GetDiscountLoc()->Ccy();
	}

	const Date& NxCcyIndexes::StartDate()const
	{
		return GetDiscountLoc()->StartDate();
	}

	double NxCcyIndexes::DiscountFactor(const Date & date)const
	{
		return GetDiscountLoc()->DiscountFactor(date);
	}

	double NxCcyIndexes::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		return GetDiscountLoc()->DiscountFactor(toDate, fromDate);
	}

	void NxCcyIndexes::AddIndexLoc(std::shared_ptr<IndexLoc> indexLoc)
	{
		std::string indexLocCcy = indexLoc->Ccy();


		if(this->discountLoc.get()==0)
		{
			this->discountLoc = indexLoc->GetFundingPtr();
		}
		else
		{
			if(indexLoc->GetFundingPtr() != this->discountLoc)
			{
				std::string errMsg = "Error : Funding curve used to calibrate "+ indexLocCcy+ " "+ indexLoc->IndexName() + " not the same as the funding curve passed to this CcyIndexes object.";
				throw NitroX::Error(errMsg);
			}
		}

		int i;
		int nbIndexLoc = (int)this->indexLocList.size();
		for(i=0;i<nbIndexLoc;i++)
		{
			if(this->indexLocList[i]->IndexName() == indexLoc->IndexName())
			{
				this->indexLocList[i] = indexLoc;
				break;
			}
		}
		if(i>=nbIndexLoc)
		{
			this->indexLocList.push_back(indexLoc);
		}
	}

	std::shared_ptr<IndexLoc> NxCcyIndexes::GetIndexLoc(const std::string & indexName)const
	{
		int i;
		for(i=0;i<(int)this->indexLocList.size();i++)
		{
			if(this->indexLocList[i]->IndexName() == indexName)
			{
				return this->indexLocList[i];
				break;
			}
		}
		// the index is not in the list: raise
		std::string errMsg = "ERROR : No local index found for " + indexName;
		throw NitroX::Error(errMsg);
	}
	
	double NxCcyIndexes::IndexRate(const Date & fromDate, const Date & toDate, const std::string & indexName, const std::string & basis)const
	{
		return this->GetIndexLoc(indexName)->IndexRate(fromDate, toDate, basis);
	}
}