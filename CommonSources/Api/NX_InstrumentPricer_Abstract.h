#ifndef __NX_INSTRUMENTPRICER_ABSTRACT_H__
#define __NX_INSTRUMENTPRICER_ABSTRACT_H__

#include <memory>
#include <string>

namespace NitroX
{

	class InstrumentPricer
	{
	public:
		virtual ~InstrumentPricer(){};
		
		virtual std::string PricerType()const=0;
	};
}

#endif /* __NX_INSTRUMENTPRICER_ABSTRACT_H__ */