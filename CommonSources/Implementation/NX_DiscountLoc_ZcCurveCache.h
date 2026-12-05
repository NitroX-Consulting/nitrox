#ifndef __NX_DISCOUNTLOC_ZCCURVECACHE_H__
#define __NX_DISCOUNTLOC_ZCCURVECACHE_H__

#include "NX_Date.h"

#include <vector>

namespace NitroX
{
	class ZcCurveCache
	{
	private:
		class CacheElmt
		{
		public:
			bool mCached;
			double mZcRate;
			double mDf;
			CacheElmt()
			{
				this->mCached=false;
				this->mZcRate = 0.0;
				this->mDf = 1.0;
			};
			void Set(double zcRate, double df)
			{
				this->mCached = true;
				this->mZcRate = zcRate;
				this->mDf = df;
			};
			bool Get(double & zcRate, double & df)
			{
				if(!this->mCached)return false;
				zcRate = this->mZcRate;
				df = this->mDf;
				return true;
			};
		};
		Date mStartDate;
		std::vector<CacheElmt> mElements;
		int nbElmt;
	public:
		ZcCurveCache()
		{
			this->Deactivate();		
		};
		virtual ~ZcCurveCache(){};

		void Deactivate()
		{
			this->nbElmt = 0;
			this->mElements.resize(0);	
		};

		void Activate(const Date & startDate, const Date & endDate)
		{
			this->mStartDate = startDate;
			this->nbElmt = 1 + (int)(endDate - startDate);
			if(this->nbElmt>0)this->mElements.resize(nbElmt);
		};

		void Set(const Date & date, double zcRate, double df)
		{
			if(this->nbElmt>0)
			{
				int pos = date - this->mStartDate;
				if(pos >= 0 && pos < this->nbElmt)
				{
					this->mElements[pos].mCached=true;
					this->mElements[pos].mZcRate=zcRate;
					this->mElements[pos].mDf=df;
				}
			}
		};

		bool Get(const Date & date, double & zcRate, double & df)const
		{
			if(this->nbElmt<=0)return false;
			int pos = date - this->mStartDate;
			if(pos >= 0 && pos < this->nbElmt)
			{
				if(this->mElements[pos].mCached)
				{
					zcRate = this->mElements[pos].mZcRate;
					df = this->mElements[pos].mDf;
					return true;
				}
			}
			return false;
		};
	};
}

#endif /* __NX_DISCOUNTLOC_ZCCURVECACHE_H__ */