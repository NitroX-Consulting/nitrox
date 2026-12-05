#ifndef __NX_PARAMS_NXMARKETPARAM_H__
#define __NX_PARAMS_NXMARKETPARAM_H__

#include <string>
#include <vector>
#include <memory>

#include "NX_Date.h"
#include "NX_Params_NxCcyCurvesParam.h"
#include "NX_Params_NxIrOptionParam.h"


namespace NitroX
{
	class NxMarketParam
	{
	private:
		std::string mName;
		Date mToday;
		std::vector<std::shared_ptr<NxCcyCurvesParam>> vpNxCcyCurvesParam;
		std::vector<std::shared_ptr<NxIrOptionParam>> vpNxIrOptionParam;

	public:
		NxMarketParam(std::string marketName, const Date & today);
		NxMarketParam(std::string marketName, const Date & today, const std::vector<std::shared_ptr<NxCcyCurvesParam>> & nxCcyCurvesParams, const std::vector<std::shared_ptr<NxIrOptionParam>> & nxIrOptionParams);

		void InsertNxCcyCurvesParam(std::shared_ptr<NxCcyCurvesParam> nxCcyCurvesParam);
		void InsertNxIrOptionParam(std::shared_ptr<NxIrOptionParam> nxIrOptionParam);

		const std::string & Name()const;
		const Date & Today()const;

		std::shared_ptr<NxCcyCurvesParam> GetCcyCurvesParam(const std::string & ccyCode)const;
		std::shared_ptr<NxIndexParam> GetIndexParam(const std::string & ccyCode, const std::string & indexName)const;
		std::shared_ptr<NxIrOptionParam> GetIrOptionParam(const std::string & underFixCcy, const std::string & underIndexCcy, const std::string & underIndexName)const;
	};
}

#endif /* __NX_PARAMS_NXMARKETPARAM_H__ */