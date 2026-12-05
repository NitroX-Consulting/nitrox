#include "NX_DiscountLoc_ZcCurve.h"

namespace NitroX
{
	const Date& ZcCurve::StartDate()const
	{
		return this->mStartDate;
	};

	ZcCurve::ZcCurve(const NitroX::Date &startDate)
	{
		this->Init(startDate);
	};

	void ZcCurve::Init(const NitroX::Date &startDate)
	{
		this->mStartDate = startDate;
	};
}
