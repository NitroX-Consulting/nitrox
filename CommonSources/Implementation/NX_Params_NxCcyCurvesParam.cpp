#include "NX_Params_NxCcyCurvesParam.h"
#include "NX_Error.h"

#include <memory>
#include <string>
#include <vector>

namespace NitroX
{

	NxCcyCurvesParam::NxCcyCurvesParam(std::string ccyCode, const std::string & defaultSwapIndex)
	{
		this->mCcyCode = ccyCode;
		this->mDefaultSwapIndex = defaultSwapIndex;
		this->vpNxIndexParam.resize(0);
	}

	NxCcyCurvesParam::NxCcyCurvesParam(std::string ccyCode, const std::string & defaultSwapIndex, const std::vector<std::shared_ptr<NxIndexParam>> & nxIndexParams)
	{
		this->mCcyCode = ccyCode;
		this->mDefaultSwapIndex = defaultSwapIndex;
		this->vpNxIndexParam.resize(0);

		int i;
		for(i=0;i<(int)nxIndexParams.size();++i)
		{
			this->InsertNxIndexParam(nxIndexParams[i]);
		}
	}

	void NxCcyCurvesParam::InsertNxIndexParam(std::shared_ptr<NxIndexParam> nxIndexParam)
	{
		int vectSize = vpNxIndexParam.size();
		int i;
		for(i=0; i<vectSize; ++i)
		{
			if(nxIndexParam->Ccy() != this->mCcyCode)
			{
				throw NitroX::Error(("Error : " + nxIndexParam->Ccy() + "-" + nxIndexParam->Name() + " does not belong to " + this->mCcyCode));
			}

			if(nxIndexParam->Name() == vpNxIndexParam[i]->Name())
			{
				vpNxIndexParam[i]=nxIndexParam;
				break;
			}
		}
		if(i>=vectSize)vpNxIndexParam.push_back(nxIndexParam);
	}

	const std::string & NxCcyCurvesParam::CcyCode()const
	{
		return this->mCcyCode;
	}

	const std::string & NxCcyCurvesParam::DefaultSwapIndex()const
	{
		return this->mDefaultSwapIndex;
	}


	std::shared_ptr<NxIndexParam> NxCcyCurvesParam::GetIndexParam(const std::string & indexName)const
	{
		int vectSize = vpNxIndexParam.size();
		int i;
		for(i=0; i<vectSize; ++i)
		{
			if(indexName == vpNxIndexParam[i]->Name())
			{
				return this->vpNxIndexParam[i];
			}
		}
		throw NitroX::Error(("Error : "+ indexName +" not found in "+ this->mCcyCode + " currency curves param."));
	}

}