#include "NX_Params_NxIndexParam.h"

#include <memory>
#include <string>

namespace NitroX
{
	NxIndexParam::NxIndexParam(const std::string & ccy, const std::string & indexName, const std::string & holidayCurrencies, const std::string & bizzDayRule, const char rollRule,
				const std::string & floatBasis, long shortLimit, 
				const std::string & shortFixBasis, const char shortFixFreq, const char shortFloatFreq, 
				const std::string & longFixBasis, const char longFixFreq, const char longFloatFreq,
				long floatFreqShortLimit)
	{
		this->Set(ccy, indexName, holidayCurrencies, bizzDayRule, rollRule, floatBasis, shortLimit, shortFixBasis, shortFixFreq, shortFloatFreq, longFixBasis, longFixFreq, longFloatFreq, floatFreqShortLimit);
	}

	void NxIndexParam::Set(const std::string & ccy, const std::string & indexName, const std::string & holidayCurrencies, const std::string & bizzDayRule, const char rollRule, 
								const std::string & floatBasis, long shortLimit, 
								const std::string & shortFixBasis, const char shortFixFreq, const char shortFloatFreq, 
								const std::string & longFixBasis, const char longFixFreq, const char longFloatFreq,
								long floatFreqShortLimit)
	{
		this->mCcy = ccy;
		this->mName = indexName;
		this->mHolidayCurrencies = holidayCurrencies;
		this->mBizzDayRule = bizzDayRule;
		this->mRollRule = rollRule;
		this->mFloatBasis = floatBasis;

		this->mShortLimit = shortLimit;
		this->mFloatFreqShortLimit = floatFreqShortLimit;

		this->mShortFixBasis = shortFixBasis;
		this->mShortFixFreq = shortFixFreq;
		this->mShortFloatFreq = shortFloatFreq;
		
		this->mLongFixBasis = longFixBasis;
		this->mLongFixFreq = longFixFreq;
		this->mLongFloatFreq = longFloatFreq;
	};

	const std::string& NxIndexParam::Ccy()const{return this->mCcy;};
	const std::string& NxIndexParam::Name()const{return this->mName;};
	const std::string& NxIndexParam::HolidayCurrencies()const{return this->mHolidayCurrencies;};
	const std::string& NxIndexParam::BizzDayRule()const{return this->mBizzDayRule;};
	const char NxIndexParam::RollRule()const{return this->mRollRule;};
	const std::string & NxIndexParam::FloatBasis()const{return this->mFloatBasis;};
	
	const std::string & NxIndexParam::ShortFixBasis()const{return this->mShortFixBasis;};
	char NxIndexParam::ShortFixFreq()const{return this->mShortFixFreq;};
	char NxIndexParam::ShortFloatFreq()const{return this->mShortFloatFreq;};

	const std::string & NxIndexParam::LongFixBasis()const{return this->mLongFixBasis;};
	char NxIndexParam::LongFixFreq()const{return this->mLongFixFreq;};
	char NxIndexParam::LongFloatFreq()const{return this->mLongFloatFreq;};

	const long & NxIndexParam::ShortLimit()const{return this->mShortLimit;};
	
	const std::string & NxIndexParam::FixBasis(long matDays) const
	{
		if(matDays>this->ShortLimit())
			return this->LongFixBasis();
		else
			return this->ShortFixBasis();

	}
	
	char NxIndexParam::FixFreq(long matDays) const
	{
		if(matDays>this->ShortLimit())
			return this->LongFixFreq();
		else
			return this->ShortFixFreq();
	}

	char NxIndexParam::FloatFreq(long matDays) const
	{
		long limit = this->ShortLimit();
		if(this->mFloatFreqShortLimit!=0)limit = this->mFloatFreqShortLimit;
		if(matDays>limit)
			return this->LongFloatFreq();
		else
			return this->ShortFloatFreq();
	}
}
