#include "NX_Datas_NxIndexData.h"

#include <memory>
#include <string>

namespace NitroX
{
	NxIndexData::NxIndexData(std::shared_ptr<NitroX::NxIndexParam> param)
	{
		this->pParam = param;
	};

	const std::string& NxIndexData::Ccy()const{return this->pParam->Ccy();};
	const std::string& NxIndexData::Name()const{return this->pParam->Name();};
	const std::string& NxIndexData::HolidayCurrencies()const{return this->pParam->HolidayCurrencies();};
	const std::string& NxIndexData::BizzDayRule()const{return this->pParam->BizzDayRule();};
	const char NxIndexData::RollRule()const{return this->pParam->RollRule();};
	const std::string & NxIndexData::FloatBasis()const{return this->pParam->FloatBasis();};
	
	const std::string & NxIndexData::ShortFixBasis()const{return this->pParam->ShortFixBasis();};
	char NxIndexData::ShortFixFreq()const{return this->pParam->ShortFixFreq();};
	char NxIndexData::ShortFloatFreq()const{return this->pParam->ShortFloatFreq();};

	const std::string & NxIndexData::LongFixBasis()const{return this->pParam->LongFixBasis();};
	char NxIndexData::LongFixFreq()const{return this->pParam->LongFixFreq();};
	char NxIndexData::LongFloatFreq()const{return this->pParam->LongFloatFreq();};

	const long & NxIndexData::ShortLimit()const{return this->pParam->ShortLimit();};

	const std::string & NxIndexData::FixBasis(long matDays) const
	{
		if(matDays>this->ShortLimit())
			return this->LongFixBasis();
		else
			return this->ShortFixBasis();

	}
	
	char NxIndexData::FixFreq(long matDays) const
	{
		if(matDays>this->ShortLimit())
			return this->LongFixFreq();
		else
			return this->ShortFixFreq();
	}

	char NxIndexData::FloatFreq(long matDays) const
	{
		if(matDays>this->ShortLimit())
			return this->LongFloatFreq();
		else
			return this->ShortFloatFreq();
	}
}