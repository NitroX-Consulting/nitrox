#include "SmartVector.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace NitroX
{
	SmartVector::SmartVector(void)
	{
		reset();
	}

	SmartVector::SmartVector(std::vector<double> pos, std::vector<double> data, char lowInterpol, char midInterpol, char highInterpol, bool ignoreZeros)
	{
		reset(pos, data, lowInterpol, midInterpol, highInterpol, ignoreZeros);	
	}

	SmartVector::~SmartVector(void)
	{
	}

	void SmartVector::reset()
	{
		this->monotone = false;
		this->axe.resize(0);
		this->dat.resize(0);
		this->lowInterp='f';
		this->midInterp='f';
		this->highInterp='f';
	}

	void SmartVector::reset(char lowInterpol, char midInterpol, char highInterpol)
	{

		this->monotone = false;
		this->axe.resize(0);
		this->dat.resize(0);
		this->lowInterp=lowInterpol;
		this->midInterp=midInterpol;
		this->highInterp=highInterpol;
	}

	void SmartVector::reset(std::vector<double> pos, std::vector<double> data, char lowInterpol, char midInterpol, char highInterpol, bool ignoreZeros)
	{
		this->monotone = false;
		this->axe.resize(0);
		this->dat.resize(0);
		this->lowInterp=lowInterpol;
		this->midInterp=midInterpol;
		this->highInterp=highInterpol;
		// No setInterp call here: inserting point by point avoids computing the coefficients twice.
		insertData(pos, data, ignoreZeros);
	}

	void SmartVector::haganWestReset(std::vector<double> pos, std::vector<double> data, bool ignoreZeros)
	{
		this->monotone = true;
		std::vector<double> posArg(0);
		std::vector<double> dataArg(0);
		if(ignoreZeros)
		{
			int i;
			for(i=0;i<(int)pos.size();++i)
			{
				if(data[i]!=0)
				{
					posArg.push_back(pos[i]);
					dataArg.push_back(data[i]);
				}
			}
		}
		else
		{
			posArg = pos;
			dataArg = data;
		}

		this->haganWestCurve.FiEstimates(posArg, dataArg);
	}

	void SmartVector::setInterp(char lowInterpol, char midInterpol, char highInterpol)
	{
		this->monotone = false;
		this->lowInterp=lowInterpol;
		this->midInterp=midInterpol;
		this->highInterp=highInterpol;
		this->calcSplineCoefs();
	}

	void SmartVector::addData(double pos, double data)
	{
		// Sorted insert via lower_bound, which also handles a point below
		// every existing one. An existing position is overwritten.
		const std::vector<double>::iterator at = std::lower_bound(axe.begin(), axe.end(), pos);
		const std::size_t k = static_cast<std::size_t>(at - axe.begin());
		if(at != axe.end() && *at == pos)
		{
			dat[k] = data;
			return;
		}
		axe.insert(at, pos);
		dat.insert(dat.begin() + static_cast<std::ptrdiff_t>(k), data);
	}

	void SmartVector::insertData(double pos, double data)
	{
		this->addData(pos, data);
		this->calcSplineCoefs();
	}
	void SmartVector::insertData(std::vector<double> pos, std::vector<double> data, bool ignoreZeros)
	{
		int nbData = pos.size();
		if(nbData == (int)data.size())
		{
			int i;
			for(i=0; i<nbData; i++)
			{
				if(!ignoreZeros || data[i]!=0.0)
				{
					addData(pos[i], data[i]);
				}

			}
		}
		this->calcSplineCoefs();
	}

	void SmartVector::getData(std::vector<double> &pos, std::vector<double> &data)
	{
		int nbData = size();
		pos.resize(nbData);
		data.resize(nbData);
		int i;
		for(i=0; i<nbData; i++)
		{	
			pos[i] = axe[i];
			data[i] = dat[i];
		}
	}

	int SmartVector::size()const
	{
		return (int)axe.size();
	}

	double SmartVector::getVal(double pos)const
	{
		if(this->monotone)return this->haganWestCurve.Interpolant(pos);

		int nbData = this->size();
		if(nbData == 0) return 0.0;	// empty vector
		if(nbData == 1) return dat[0]; // single value

		// two or more values: interpolate

		char interPos = 'm';
		if(pos <= axe[0])interPos = 'l';
		if(pos >= axe[nbData-1])interPos = 'h';

		char interp;
		switch(interPos)
		{
		case 'l':
			interp = lowInterp;
			if(interp == 'q' && nbData<3)interp='l'; // a quadratic spline needs 3 points: fall back to linear
			switch(interp)
			{
			case 'f':
				return dat[0];
				break;
			case 's':
				return Matrix::interpol(pos, axe[0], axe[1], dat[0], dat[1], 's');
				break;
			case 'q':
				return this->splineElement[0].getVal(pos);
				break;
			case 't':	//interp en linrt
				return Matrix::interpol(pos, axe[0], axe[1], dat[0], dat[1], 't');
				break;
			case 'l': default:
				return Matrix::interpol(pos, axe[0], axe[1], dat[0], dat[1], 'l');
				break;
			}
			break;
		case 'h':
			interp = highInterp;
			if(interp == 'q' && nbData<3)interp='l'; // a quadratic spline needs 3 points: fall back to linear
			switch(interp)
			{
			case 'f':
				return dat[nbData-1];
				break;
			case 's':
				return Matrix::interpol(pos, axe[nbData-2], axe[nbData-1], dat[nbData-2], dat[nbData-1], 's');
				break;
			case 'q':
				return this->splineElement[std::max(0,nbData-3)].getVal(pos);
				break;
			case 't':	//interp en linrt
				return Matrix::interpol(pos, axe[nbData-2], axe[nbData-1], dat[nbData-2], dat[nbData-1], 't');
				break;

			case 'l': default:
				return Matrix::interpol(pos, axe[nbData-2], axe[nbData-1], dat[nbData-2], dat[nbData-1], 'l');
				break;
			}
			break;
		case 'm': default:
			interp = midInterp;
			if(interp == 'q' && nbData<3)interp='l'; // a quadratic spline needs 3 points: fall back to linear

			// find the bracketing interval
			int i;
			for(i=1; i<nbData; i++)
			{
				if(pos < axe[i])break;
			}

			switch(interp)
			{
			case 'f':
				return dat[i-1];	// flat: take the left value
				break;
			case 's':
				return Matrix::interpol(pos, axe[i-1], axe[i], dat[i-1], dat[i], 's');
				break;
			case 'q':
				return this->splineElement[std::max(0,i-2)].getVal(pos);
				break;
			case 't':	//interp en linrt
				return Matrix::interpol(pos, axe[i-1], axe[i], dat[i-1], dat[i], 't');
				break;
			case 'l': default:
				return Matrix::interpol(pos, axe[i-1], axe[i], dat[i-1], dat[i], 'l');
				break;
			}
			break;
		}
	}

	bool SmartVector::calcSplineCoefs()
	{
		if(this->lowInterp!='q' && this->midInterp !='q' && this->highInterp !='q')return true; // no zone uses quadratic: no splines needed
		
		int nbSplines = this->size()-2;
		if(nbSplines<1)return true;	// a quadratic spline needs at least 3 points
		this->splineElement.resize(nbSplines);
		int i;
		std::vector<double> x(3,0.0);
		std::vector<double> y(3,0.0);
		for(i=0;i<nbSplines;i++)
		{
			x[0] = this->axe[i];
			x[1] = this->axe[i+1];
			x[2] = this->axe[i+2];
			y[0] = this->dat[i];
			y[1] = this->dat[i+1];
			y[2] = this->dat[i+2];
			if(!splineElement[i].init(x,y))return false;
		}
		return true;
	}


	void SmartVector::getVal(std::vector<double> &val, std::vector<double> pos)const
	{
		int nbRes = pos.size();
		val.resize(nbRes);
		int i;
		for(i=0; i<nbRes; i++)
			val[i] = getVal(pos[i]);
	}

	char SmartVector::getInterp(char range)
	{
		switch(range)
		{
		case 'l':
			return this->lowInterp;
		case 'h':
			return this->highInterp;
		case 'm': default:
			return this->midInterp;
		}
	}

	// DateSmartVector Object Implementation

	void DateSmartVector::init(Date startDate, char lowInterp, char midInterp, char highInterp)
	{
		this->startDate = startDate;
		this->smartVect.reset();
		this->smartVect.setInterp(lowInterp, midInterp, highInterp);
	}

	void DateSmartVector::init(Date startDate, char lowInterp, char midInterp, char highInterp, std::vector<Date> dates, std::vector<double> values)
	{
		this->startDate = startDate;
		int nbPoints = dates.size();
		std::vector<double> pos(nbPoints);

		int i;
		for(i=0;i<nbPoints;i++)
			pos[i] = dates[i] - this->startDate;
		this->smartVect.reset(pos, values, lowInterp, midInterp, highInterp);
	}

	void DateSmartVector::insertData(Date dt, double value)
	{
		double pos = dt-this->startDate;
		this->smartVect.insertData(pos, value);
	}

	void DateSmartVector::insertData(std::vector<Date> dates, std::vector<double> values)
	{
		int nbPoints = dates.size();
		std::vector<double> pos(nbPoints);

		int i;
		for(i=0;i<nbPoints;i++)
			pos[i] = dates[i] - this->startDate;
		this->smartVect.insertData(pos, values);
	}

	double DateSmartVector::getVal(Date dt)const
	{
		return (this->smartVect.getVal(dt - this->startDate));
	}

	void DateSmartVector::getVal(std::vector<double> &data, std::vector<Date> pos)const
	{
		int nbPos = pos.size();
		data.resize(nbPos);
		int i;

		for(i=0;i<nbPos;i++)
			data[i]=this->getVal(pos[i]);

	}

	Date DateSmartVector::getStartDate()
	{
		return this->startDate;
	}

	void DateSmartVector::getData(std::vector<Date> &dates, std::vector<double> &data)
	{
		std::vector<double> pos;
		this->smartVect.getData(pos, data);
		int nbPoints = pos.size();
		dates.resize(nbPoints);
		int i;
		for(i=0;i<nbPoints;i++)
		{
			dates[i] = this->startDate;
			dates[i].AddDay((int)pos[i]);
		}
	}

	char DateSmartVector::getInterp(char range)
	{
		return this->smartVect.getInterp(range);
	}

	int DateSmartVector::size()
	{
		return this->smartVect.size();
	}
}