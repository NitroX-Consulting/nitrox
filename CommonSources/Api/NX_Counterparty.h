#ifndef __NX_COUNTERPARTY_H__
#define __NX_COUNTERPARTY_H__

#include <string>
#include <vector>
#include <memory>

namespace NitroX
{

	class NxCounterparty
	{
	private:
		std::string mName;

	public:
		NxCounterparty()
		{
			this->mName="";
		};
		NxCounterparty(const std::string & name)
		{
			this->mName = name;
		};
		
		const std::string & Name()const
		{
			return this->mName;
		};
	};
}

#endif /* __NX_COUNTERPARTY_H__ */