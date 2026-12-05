#include "Spline.h"
#include "NX_Error.h"
#include <cmath>
#include <string>
#include <vector>

#define _USE_MATH_DEFINES

namespace NitroX
{
	Spline::Spline(void)
	{
		this->matrixOk=false;
		this->coefsOk=false;
	}

	bool Spline::init(std::vector<double> x, std::vector<double> y)
	{
		if(!this->initAxis(x))return false;
		if(!this->calcCoefs(y))return false;
		return true;
	}

	bool Spline::initAxis(std::vector<double> x)
	{
		coefsOk = false;
		int nbPoints = x.size();

		M.reset(nbPoints);
		int i,j;
		std::vector<double> col(nbPoints);
		for(j=0;j<nbPoints; j++)
		{
			for(i=0;i<nbPoints;i++)
			{
				if(j==0)
					col[i] = 1.0;	// avoids 0^0 when an x is zero
				else
					col[i] = pow(x[i],j);
			}
			M.writeCol(j,col);
		}
		if(!M.invert())return (matrixOk=false);
		return (matrixOk=true);
	}

	bool Spline::calcCoefs(std::vector<double> y)
	{
		if(!matrixOk)return(coefsOk=false);
		int nbPoints = M.size();
		if(nbPoints != (int)y.size())return (coefsOk=false);
		this->coefs.resize(nbPoints);
		this->coefs = M * y;
		return (coefsOk=true);
	}

	double Spline::getVal(double x)const
	{
		if(!coefsOk)
		{
			std::string errMsg = "Spline Error -> Spline::getVal(double x) -> ok=false";
			throw NitroX::Error(errMsg);
		}
		int nbCoefs = this->coefs.size();
		int i;
		double res = this->coefs[0];
		for(i=1;i<nbCoefs;i++)
			res += this->coefs[i] * pow(x,i);
		return res;
	}

	bool Spline::getVal(std::vector<double> &data, std::vector<double> pos)const
	{
		if(!coefsOk)return false;
		
		int nbPoints = pos.size();
		data.resize(nbPoints,0.0);
		int i;
		for(i=0;i<nbPoints;i++)
			data[i]=this->getVal(pos[i]);
		return true;
	}
}