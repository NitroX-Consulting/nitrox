#include "NX_Params_NxMarketParam.h"
#include "NX_Error.h"

#include <memory>
#include <string>
#include <vector>

namespace NitroX
{
	NxMarketParam::NxMarketParam(std::string name, const Date & today)
	{
		this->mName = name;
		this->mToday = today;
		this->vpNxCcyCurvesParam.resize(0);
		this->vpNxIrOptionParam.resize(0);
	}


	NxMarketParam::NxMarketParam(std::string name, const Date & today, const std::vector<std::shared_ptr<NxCcyCurvesParam>> & nxCcyCurvesParams, const std::vector<std::shared_ptr<NxIrOptionParam>> & nxIrOptionParams)
	{
		this->mName = name;
		this->mToday = today;
		this->vpNxCcyCurvesParam.resize(0);
		this->vpNxIrOptionParam.resize(0);

		int i;
		for(i=0;i<(int)nxCcyCurvesParams.size();++i)
		{
			this->InsertNxCcyCurvesParam(nxCcyCurvesParams[i]);
		}

		for(i=0;i<(int)nxIrOptionParams.size();++i)
		{
			this->InsertNxIrOptionParam(nxIrOptionParams[i]);
		}
	}

	void NxMarketParam::InsertNxCcyCurvesParam(std::shared_ptr<NxCcyCurvesParam> nxCcyCurvesParam)
	{
		int vectSize = vpNxCcyCurvesParam.size();
		int i;
		for(i=0; i<vectSize; ++i)
		{
			if(nxCcyCurvesParam->CcyCode() == vpNxCcyCurvesParam[i]->CcyCode())
			{
				vpNxCcyCurvesParam[i]=nxCcyCurvesParam;
				break;
			}
		}
		if(i>=vectSize)vpNxCcyCurvesParam.push_back(nxCcyCurvesParam);
	}

	void NxMarketParam::InsertNxIrOptionParam(std::shared_ptr<NxIrOptionParam> nxIrOptionParam)
	{
		int vectSize = vpNxIrOptionParam.size();
		int i;
		for(i=0; i<vectSize; ++i)
		{
			if(nxIrOptionParam->Name() == vpNxIrOptionParam[i]->Name())
			{
				vpNxIrOptionParam[i]=nxIrOptionParam;
				break;
			}
		}
		if(i>=vectSize)vpNxIrOptionParam.push_back(nxIrOptionParam);
	}

	const Date & NxMarketParam::Today()const
	{
		return this->mToday;
	}

	const std::string & NxMarketParam::Name()const
	{
		return this->mName;	
	}

	std::shared_ptr<NxCcyCurvesParam> NxMarketParam::GetCcyCurvesParam(const std::string & ccyCode)const
	{
		int vectSize = vpNxCcyCurvesParam.size();
		int i;
		for(i=0; i<vectSize; ++i)
		{
			if(ccyCode == vpNxCcyCurvesParam[i]->CcyCode())
			{
				return vpNxCcyCurvesParam[i];
			}
		}
		throw NitroX::Error(("Error : " + ccyCode + " ccy curve param not found in "+ this->mName + " market param."));

	}

	std::shared_ptr<NxIndexParam> NxMarketParam::GetIndexParam(const std::string & ccyCode, const std::string & indexName)const
	{
		return this->GetCcyCurvesParam(ccyCode)->GetIndexParam(indexName);
	}

	std::shared_ptr<NxIrOptionParam> NxMarketParam::GetIrOptionParam(const std::string & underFixCcy, const std::string & underIndexCcy, const std::string & underIndexName)const
	{
		std::string searchedName = underFixCcy + "-" + underIndexCcy +"-"+ underIndexName;
		int vectSize = this->vpNxIrOptionParam.size();
		int i;
		for(i=0; i<vectSize; ++i)
		{
			
			if(searchedName == this->vpNxIrOptionParam[i]->Name())
			{
				return this->vpNxIrOptionParam[i];
			}
		}
		throw NitroX::Error(("Error : " + searchedName + " option param not found in "+ this->mName + " market param."));
	}

}