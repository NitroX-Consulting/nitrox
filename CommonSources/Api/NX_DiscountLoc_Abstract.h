#ifndef __NX_DISCOUNTLOC_ABSTRACT_H__
#define __NX_DISCOUNTLOC_ABSTRACT_H__

#include <string>
#include <memory>

#include "NX_DiscountLoc_NxShape.h"
#include "NX_DiscountLoc_ZcCurve.h"

namespace NitroX
{
	class DiscountLoc: public ZcCurve
	{
	public:
		virtual ~DiscountLoc(){};
		virtual std::shared_ptr<NitroX::DiscountLoc> MakeDuplicate()const=0;
		virtual void RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape){};
		virtual void RiskChangeShape(std::shared_ptr<NxShape> newShape){};
		virtual void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)=0;
		virtual const std::string & Ccy()const=0;		// currency of this discount curve
		virtual std::shared_ptr<NitroX::NxShape> GetShape()=0;
	};
}

#endif /* __NX_DISCOUNTLOC_ABSTRACT_H__ */