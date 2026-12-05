#ifndef __NX_PARAMS_NXINDEXPARAM_H__
#define __NX_PARAMS_NXINDEXPARAM_H__

#include <string>
#include <vector>
#include <memory>

namespace NitroX
{
	class NxIndexParam
	{
	private:
		std::string mCcy;
		std::string mName;
		std::string mHolidayCurrencies;
		std::string mBizzDayRule;
		char mRollRule;
		std::string mFloatBasis;
		
		long mShortLimit;
		long mFloatFreqShortLimit;	//only to handle the awkward 1Y EUR case
		
		std::string mShortFixBasis;
		char mShortFixFreq;
		char mShortFloatFreq;

		std::string mLongFixBasis;
		char mLongFixFreq;
		char mLongFloatFreq;

	public:
		NxIndexParam(const std::string & ccy, const std::string & indexName, const std::string & holidayCurrencies, const std::string & bizzDayRule, const char rollRule,
				const std::string & floatBasis, long shortLimit, 
				const std::string & shortFixBasis, const char shortFixFreq, const char shortFloatFreq, 
				const std::string & longFixBasis, const char longFixFreq, const char longFloatFreq, 
				long floatFreqShortLimit=0);


		void Set(const std::string & ccy, const std::string & indexName, const std::string & holidayCurrencies, const std::string & bizzDayRule, const char rollRule,
				const std::string & floatBasis, long shortLimit, 
				const std::string & shortFixBasis, const char shortFixFreq, const char shortFloatFreq, 
				const std::string & longFixBasis, const char longFixFreq, const char longFloatFreq,
				long floatFreqShortLimit=0);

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

	};
}

#endif /* __NX_PARAMS_NXINDEXPARAM_H__ */