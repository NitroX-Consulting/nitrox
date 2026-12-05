#ifndef _SMARTVECTOR_H_
#define _SMARTVECTOR_H_

#include <vector>

#include "Matrix.h"
#include "Spline.h"
#include "NX_ZcCurve_NxHaganWest.h"
#include "NX_Date.h"


namespace NitroX
{
	class SmartVector
	{
	public:
		SmartVector();
		SmartVector(std::vector<double> pos, std::vector<double> data, char lowInterpol, char midInterpol, char highInterpol, bool ignoreZeros=false);
		~SmartVector();
		void reset();
		void reset(char lowInterpol, char midInterpol, char highInterpol);
		void reset(std::vector<double> pos, std::vector<double> data, char lowInterpol, char midInterpol, char highInterpol, bool ignoreZeros=false);
		void setInterp(char lowInterpol, char midInterpol, char highInterpol);

		void haganWestReset(std::vector<double> pos, std::vector<double> data, bool ignoreZeros=false);
		
		void insertData(double pos, double data);
		void insertData(std::vector<double> pos, std::vector<double> data, bool ignoreZeros=false);
		void getData(std::vector<double> &pos, std::vector<double> &data);
		char getInterp(char range); //range can be either 'l' 'm' or 'h';

		int size()const;
		double getVal(double pos)const;
		void getVal(std::vector<double> &data, std::vector<double> pos)const;

	private:

		bool monotone;
		NxMonotoneConvex haganWestCurve;

		char lowInterp, midInterp, highInterp;	// interpolation parameters f:flat, l:linr, s:sqr, q:quadratic spline
		std::vector<double> axe;	//axis vector
		std::vector<double> dat;	//value vector

		void addData(double pos, double data);	// private: each call would trigger a spline recalculation
		
		// quadratic spline data:
		std::vector<Spline> splineElement;
		bool calcSplineCoefs();

	};

	class DateSmartVector	// a SmartVector indexed by dates instead of doubles
	{
	public:
		void init(Date startDate, char lowInterp, char midInterp, char highInterp);
		void init(Date startDate, char lowInterp, char midInterp, char highInterp, std::vector<Date> dates, std::vector<double> values);
		void insertData(Date dt, double value);
		void insertData(std::vector<Date> dates, std::vector<double> values);

		int size();
		double getVal(Date dt)const;
		void getVal(std::vector<double> &data, std::vector<Date> pos)const;

		Date getStartDate();
		void getData(std::vector<Date> &dates, std::vector<double> &data);
		char getInterp(char range);
		
	private:
		Date startDate;		// reference start date of the curve (usually today)
		SmartVector smartVect;	
	};
}
#endif // _SMARTVECTOR_H_