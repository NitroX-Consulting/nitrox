#ifndef __NX_PARAMS_NXCCYCURVESPARAM_H__
#define __NX_PARAMS_NXCCYCURVESPARAM_H__

#include <string>
#include <vector>
#include <memory>

#include "NX_Params_NxIndexParam.h"

namespace NitroX
{
	class NxCcyCurvesParam
	{
	private:
		std::string mCcyCode;
		std::string mDefaultSwapIndex;
		std::vector<std::shared_ptr<NxIndexParam>> vpNxIndexParam;

	public:
		NxCcyCurvesParam(std::string ccyCode, const std::string & defaultSwapIndex);
		NxCcyCurvesParam(std::string ccyCode, const std::string & defaultSwapIndex, const std::vector<std::shared_ptr<NxIndexParam>> & nxIndexParams);
		NxCcyCurvesParam(const NxCcyCurvesParam &);
		NxCcyCurvesParam &operator=(const NxCcyCurvesParam &);

		void InsertNxIndexParam(std::shared_ptr<NxIndexParam> nxIndexParam);

		const std::string & CcyCode()const;
		const std::string & DefaultSwapIndex()const;

		std::shared_ptr<NxIndexParam> GetIndexParam(const std::string & indexName)const;
	};
}

#endif /* __NX_PARAMS_NXCCYCURVESPARAM_H__ */