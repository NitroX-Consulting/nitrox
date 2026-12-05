#include "NX_DiscountLoc_NxZcCurve.h"
#include "NX_Error.h"

#include <string>
#include <vector>
#include <cmath>

namespace NitroX
{
	void NxZcCurve::Init(const Date& startDate, char lowInterp, char midInterp, char highInterp)
	{
		this->ZcCurve::Init(startDate);
		this->mRates.Init(lowInterp, midInterp, highInterp);
		this->monotone=false;
		this->mCollarMode = NxMonotoneConvex::SignAwareCollar;
	};

	void  NxZcCurve::InitHaganWest(const Date& startDate, NxMonotoneConvex::CollarMode collarMode)
	{
		this->ZcCurve::Init(startDate);
		this->mRates.Init('f', 'l', 't');
		this->monotone=true;
		this->mCollarMode = collarMode;
	}

	int NxZcCurve::Size()const
	{
		return this->mRates.Size();
	};

	double NxZcCurve::ZcRate(const Date & date)const
	{
		if(this->mStartDate >= date) return 0.0;
		if(this->mRates.Size()==0) return 0.0;

		double t = ((double)(date - this->mStartDate))/365.25 ;
		if(this->monotone)
			return this->haganWestCurve.Interpolant(t);
		else
			return this->mRates.getVal(t);
	};

	double NxZcCurve::ZcRate(const Date & startDate, const Date & endDate)const
	{
		if(startDate == endDate) return 0.0;
		if(this->mRates.Size()==0) return 0.0;
		
		double tStart = ((double)(startDate - this->mStartDate))/365.25 ;
		double rStart;
		if(this->monotone)
			rStart = this->haganWestCurve.Interpolant(tStart);
		else
			rStart = this->mRates.getVal(tStart);

		double tEnd = ((double)(endDate - this->mStartDate))/365.25 ;
		double rEnd;
		if(this->monotone)
			rEnd = this->haganWestCurve.Interpolant(tEnd);	
		else
			rEnd = this->mRates.getVal(tEnd);

		return (rEnd*tEnd-rStart*tStart)/(tEnd-tStart);
	}
	
	double NxZcCurve::DiscountFactor(const Date & date)const
	{
		if(this->mStartDate >= date) return 1.0;
		if(this->mRates.Size()==0) return 1.0;

		double t = ((double)(date - this->mStartDate))/365.25 ;
		double r;
		if(this->monotone)
			r = this->haganWestCurve.Interpolant(t);
		else
			r = this->mRates.getVal(t);
		return exp(-r*t);	
	};

	double NxZcCurve::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		if(fromDate == toDate) return 1.0;
		if(this->mRates.Size()==0) return 1.0;
		
		double tStart = ((double)(toDate - this->mStartDate))/365.25 ;
		double rStart;
		if (tStart<=0.0)rStart =0.0;
		else 
		{
			if(this->monotone)
				rStart = this->haganWestCurve.Interpolant(tStart);
			else
				rStart = this->mRates.getVal(tStart);
		}

		double tEnd = ((double)(fromDate - this->mStartDate))/365.25 ;
		double rEnd;
		if(tEnd<=0.0)rEnd = 0.0;
		else 
		{
			if(this->monotone)
				rEnd = this->haganWestCurve.Interpolant(tEnd);
			else
				rEnd= this->mRates.getVal(tEnd);
		}

		double t = tEnd-tStart ;
		double r = (rEnd*tEnd-rStart*tStart)/t;

		return exp(-r*t);	//one exp() instead of two
	};

	void NxZcCurve::SetZeroRates(const Date& startDate, const std::vector<Date> & zcDates, const std::vector<double> & zcRates, char lowExtrapol, char interpol, char highExtrapol)
	{
		this->monotone=false;
		this->mRates.Init(lowExtrapol, interpol, highExtrapol);
		int nbDates = zcDates.size();
		if(nbDates != (int)zcRates.size())
		{
			throw NitroX::Error("Error : zcDates and zcRates vectors must have the same size.");
		};

		this->mStartDate = startDate;
		std::vector<double> pos(nbDates);
		int i;
		for(i=0;i<nbDates; ++i)
		{
			pos[i] = ((double)(zcDates[i] - this->mStartDate))/365.25;
		};
		this->mRates.InsertData(pos, zcRates);
	};

	void NxZcCurve::SetZeroRates(const Date& startDate, const std::vector<Date> & zcDates, const std::vector<double> & zcRates)
	{
		int nbDates = zcDates.size();
		if(nbDates != (int)zcRates.size())
		{
			throw NitroX::Error("Error : zcDates and zcRates vectors must have the same size.");
		};

		this->mStartDate = startDate;
		std::vector<double> pos(nbDates);
		int i;
		for(i=0;i<nbDates; ++i)
		{
			pos[i] = ((double)(zcDates[i] - this->mStartDate))/365.25;
		};
		this->mRates.InsertData(pos, zcRates);

		if(this->monotone)
		{
			std::vector<double> orderedPos;
			std::vector<double> orderedRates;	
			this->mRates.GetData(orderedPos, orderedRates);
			this->haganWestCurve.FiEstimates(orderedPos, orderedRates, false, this->mCollarMode);
		}
	};

	void NxZcCurve::SetZeroRate(const Date& zcDate, double zcRate)
	{
		Date tmpDt(zcDate);
		double pos = ((double)(tmpDt - this->mStartDate))/365.25;
		this->mRates.InsertData(pos, zcRate);
		if(this->monotone)
		{
			std::vector<double> orderedPos;
			std::vector<double> orderedRates;	
			this->mRates.GetData(orderedPos, orderedRates);
			this->haganWestCurve.FiEstimates(orderedPos, orderedRates, false, this->mCollarMode);
		}
	};

	void NxZcCurve::GetData(std::vector<double> & pos, std::vector<double> & zcRates)const
	{
		this->mRates.GetData(pos, zcRates);
	};
}
