#ifndef __NX_PRICERINPUTS_ABSTRACT_H__
#define __NX_PRICERINPUTS_ABSTRACT_H__

#include <string>

namespace NitroX
{
	class PricerInputs
	{
	public:
		virtual ~PricerInputs(){};
		virtual std::string InputType()const=0;
	};
}

#endif /* __NX_PRICERINPUTS_ABSTRACT_H__ */