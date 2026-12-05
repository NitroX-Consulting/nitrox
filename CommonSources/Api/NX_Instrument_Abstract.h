#ifndef __NX_INSTRUMENT_ABSTRACT_H__
#define __NX_INSTRUMENT_ABSTRACT_H__

#include <string>
#include "NX_Error.h"
#include <memory>

#include "NX_Date.h"
#include "NX_NxWallet.h"
#include "NX_IndexGlob_Abstract.h"


namespace NitroX
{
	class InstrumentPricer;

	class NxCdsCurve;

	/// Base of every priceable instrument.
	///
	/// The pricing contract is `Pv(const IndexGlob&, pvDate) -> NxWallet`: the
	/// whole market is passed at call time (an instrument never stores curves),
	/// and the result is one amount per currency. Instruments that cannot price
	/// off an IndexGlob throw from the default below; `NxSwap` overrides it and
	/// portfolios rely on it. Credit instruments use the `NxCdsCurve` overload.

	class Instrument
	{
	public:
		virtual ~Instrument(){};

		virtual std::string InstrumentType()const=0;
		virtual void SetPricer(std::shared_ptr<InstrumentPricer>)=0;
		virtual NxWallet Pv(const IndexGlob &,  const Date & pvDt)const
		{
			std::string errMsg = "Cannot compute PV of ";
			errMsg += this->InstrumentType();
			errMsg += " with IndexGlob";
			throw NitroX::Error(errMsg);
			NxWallet res;
			return res;
		};

		virtual NxWallet Pv(const NxCdsCurve &,  const Date & pvDt)const
		{
			std::string errMsg = "Cannot compute PV of ";
			errMsg += this->InstrumentType();
			errMsg += " with NxCdsCurve";
			throw NitroX::Error(errMsg);
			NxWallet res;
			return res;
		};
	};
}

#endif /* __NX_INSTRUMENT_ABSTRACT_H__ */