#ifndef __NX_DATAS_NXINDEXDATA_H__
#define __NX_DATAS_NXINDEXDATA_H__

#include <string>
#include <memory>

#include "NX_Params_NxIndexParam.h"


namespace NitroX
{
	class NxIndexData
	{
	protected:
		std::shared_ptr<NitroX::NxIndexParam> pParam;

	public:
		NxIndexData(){};
		NxIndexData(std::shared_ptr<NitroX::NxIndexParam> param);

		const std::string& Ccy()const;
		const std::string& Name()const;
		const std::string& HolidayCurrencies()const;
		const std::string& BizzDayRule()const;
		const char RollRule()const;
		const std::string & FloatBasis()const;
		
		const std::string & ShortFixBasis()const;
		char ShortFixFreq()const;
		char ShortFloatFreq()const;

		const std::string & LongFixBasis()const;
		char LongFixFreq()const;
		char LongFloatFreq()const;

		const long & ShortLimit()const;

		const std::string & FixBasis(long matDays) const;
		char FixFreq(long matDays) const;
		char FloatFreq(long matDays) const;

		std::shared_ptr<NitroX::NxIndexParam> GetParamPtr(){return this->pParam;};
	};
}

#endif /* __NX_DATAS_NXINDEXDATA_H__ */