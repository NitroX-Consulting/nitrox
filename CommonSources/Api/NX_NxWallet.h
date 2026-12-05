#ifndef __NX_NXWALLET_H__
#define __NX_NXWALLET_H__

#include <string>
#include <vector>

namespace NitroX
{
	class NxWallet
	{
	private:
		std::vector<std::string> vCcy;
		std::vector<double> vAmount;

	public:
		NxWallet()
		{
			this->vCcy.resize(0);
			this->vAmount.resize(0);
		};

		int size()const
		{
			return (int)(this->vCcy.size());
		};

		const std::vector<std::string> & Ccy()const
		{
			return this->vCcy;
		}

		const std::vector<double> & Amount()const
		{
			return this->vAmount;
		}

		double Amount(const std::string & ccy)
		{
			int i;
			for(i=0;i<(int)this->vCcy.size();++i)
			{
				if(ccy == this->vCcy[i])
				{
					return this->vAmount[i];
				};
			};
			return 0.0;
		}

		void Add(std::string ccy, double amount, double coef = 1.0)
		{
			int i;
			bool found = false;
			for(i=0;i<(int)this->vCcy.size();++i)
			{
				if(ccy == this->vCcy[i])
				{
					this->vAmount[i] += coef * amount;
					found=true;
					break;
				};
			};
			if(!found)
			{
				this->vCcy.push_back(ccy);
				this->vAmount.push_back(coef * amount);
			}
		}

		
		NxWallet Add(const NxWallet& that, double coef = 1.0)
		{
			int i;
			for(i=0;i<(int)that.size();++i)
			{
				this->Add(that.Ccy()[i], that.Amount()[i], coef);
			}
			return *this;
		}
		
		NxWallet operator+(const NxWallet& that)const
		{
			NxWallet res = *this;
			res.Add(that);
			return res;
			}

		NxWallet operator-(const NxWallet& that)const
		{
			NxWallet res = *this;
			res.Add(that, -1.0);
			return res;
		}

		NxWallet operator+=(const NxWallet& that)
		{
			*this = (*this) + that;
			return *this;
		}

		NxWallet operator-=(const NxWallet& that)
		{
			*this = (*this) - that;
			return *this;
		}
	};
}

#endif /* __NX_NXWALLET_H__ */