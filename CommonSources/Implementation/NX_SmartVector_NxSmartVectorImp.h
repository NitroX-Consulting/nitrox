#ifndef __NX_SMARTVECTOR_NXSMARTVECTORIMP_H__
#define __NX_SMARTVECTOR_NXSMARTVECTORIMP_H__

#include <vector>
#include "NX_Error.h"
#include <cmath>
#include <string>


namespace NitroXimp
{
	class NxSmartVectorImp
	{
	private:
		double interpol(double x, const double & x1, const double & x2, const double & y1, const double & y2, const char interp)const
		{
			if(x1==x2) return y1;	//avoids a division by zero when interpolating on a single point, which is meaningless anyway
			if(y1==y2) return y1;
			if(x==x1) return y1;
			if(x==x2) return y2;	//avoids edge effects

			switch(interp)
			{
			case 'l':
				return (y1 + (x-x1) * (y2-y1) / (x2-x1));
				break;

			case 's':
				return ((sqrt(x2) * (x1 - x) * y2 + sqrt(x1) * (x - x2) * y1) / (sqrt(x2) * (x1 - x) + sqrt(x1) * (x - x2)));
				break;

			case 't':
				if(x==0.0) return 0.0;
				return ((x1*y1 + (x-x1) * (x2*y2-x1*y1) / (x2-x1))/x);
				break;

			case 'f':
				if(x>=x2)return y2;
				return y1;
				break;

			}
			return 0.0;
		};

		class VectElmt
		{
		public:
			VectElmt(){};
			VectElmt(double pos, double dat)
			{
				this->mPos = pos;
				this->mDat = dat;
			};

			double mPos;	//position
			double mDat;	//data
			
			bool operator<(const VectElmt & that)const	//required by the sort algorithms
			{
				return this->mPos<that.mPos;
			};
		};

		std::vector<VectElmt> mElements;
		char mLowInterp, mMidInterp, mHighInterp;


	public:
		void Init(char lowInterp, char midInterp, char highInterp)
		{
			this->mLowInterp = lowInterp;
			this->mMidInterp = midInterp;
			this->mHighInterp = highInterp;
			this->mElements.resize(0);
		};

		int Size()const
		{
			return this->mElements.size();
		};

		void GetData(std::vector<double> & pos, std::vector<double> & dat)const
		{
			pos.resize(0);
			dat.resize(0);
			int i;
			for(i=0; i<(int)this->mElements.size(); ++i)
			{
				pos.push_back(this->mElements[i].mPos);
				dat.push_back(this->mElements[i].mDat);
			}
		};

		void InsertData(const double & pos, const double & dat)
		{
			std::vector<VectElmt>::iterator it;
			bool notinserted = true;
			for (it = mElements.begin(); it!=mElements.end(); ++it)
			{
				if(it->mPos>=pos)
				{
					if(it->mPos==pos)
					{
						it->mDat=dat;
					}
					else
					{
						VectElmt tmpElmt(pos, dat);
						this->mElements.insert(it, tmpElmt);
					}
					notinserted = false;
					break;
				};
			};

			// Comparing against mElements.end() here crashed under a debug build;
			// a bool flag replaces the iterator test.
			if(notinserted)
			{
				VectElmt tmpElmt(pos, dat);
				this->mElements.push_back(tmpElmt);
			};

		};

		void InsertData(const std::vector<double> & pos, const std::vector<double> & dat)
		{
			int nbDat = pos.size();
			if(nbDat!=(int)dat.size())
			{
				throw NitroX::Error("Error : pos and dat vectors do not have the same size.");
			};

			int i;
			for(i=0; i<nbDat; ++i)
			{
				this->InsertData(pos[i], dat[i]);
			};
		};

		double getVal(double pos)const
		{
			int nbElmt = this->mElements.size();
			if(nbElmt==0)
			{
				throw NitroX::Error("Error : SmartVector is empty.");
			};
			if(nbElmt==1)
			{
				return this->mElements[0].mDat;
			};

			
			if(pos <= this->mElements[0].mPos)	//below the first point
			{
				return this->interpol(pos, mElements[0].mPos, mElements[1].mPos, mElements[0].mDat, mElements[1].mDat, this->mLowInterp); 
			};

			if(pos >= this->mElements[nbElmt-1].mPos)	//above the last point
			{
				return this->interpol(pos, mElements[nbElmt-2].mPos, mElements[nbElmt-1].mPos, mElements[nbElmt-2].mDat, mElements[nbElmt-1].mDat, this->mHighInterp); 
			};

			// neither low nor high, so midInterp applies
			int i;
			for(i=1; i<nbElmt; i++)		// find the bracketing interval
			{
				if(pos < this->mElements[i].mPos)break;
			};
			return this->interpol(pos, mElements[i-1].mPos, mElements[i].mPos, mElements[i-1].mDat, mElements[i].mDat, this->mMidInterp);
		};
	};
}

#endif /* __NX_SMARTVECTOR_NXSMARTVECTORIMP_H__ */