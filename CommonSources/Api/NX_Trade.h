#ifndef __NX_TRADE_H__
#define __NX_TRADE_H__

#include <string>
#include <vector>
#include <memory>

#include "NX_Date.h"
#include "NX_Counterparty.h"
#include "NX_Instrument_Abstract.h"
#include "NX_NxWallet.h"
#include "NX_IndexGlob_Abstract.h"

namespace NitroX
{
	class NxCdsCurve;	// credit pricing passes it through by reference only
	class TradeCashFlow
	{
		std::string mCcy;
		double mAmount;
		Date mDate;
	};

	class NxTrade
	{
	private:
		std::shared_ptr<NxCounterparty> pCounterparty;
		std::shared_ptr<Instrument> pInstrument;
		Date mTradeDate;
		std::vector<TradeCashFlow> mPrice;
		std::vector<TradeCashFlow> pastPayments;

	public:
		void Init(
			std::shared_ptr<NxCounterparty> counterparty,
			std::shared_ptr<Instrument> instrument)

		{
			this->pCounterparty = counterparty;
			this->pInstrument = instrument;
		}

		NxWallet Pv(const IndexGlob & indexGlob,  const Date & pvDt)const
		{
			return this->pInstrument->Pv(indexGlob, pvDt);
		}
		
		NxWallet Pv(const NxCdsCurve & cdsCurve,  const Date & pvDt)const
		{
			return this->pInstrument->Pv(cdsCurve, pvDt);
		}

	};
}

#endif /* __NX_TRADE_H__ */