#ifndef _SPLINE_H_
#define _SPLINE_H_

#include <vector>

#include "Matrix.h"


namespace NitroX
{
	class Spline
	{
	public:
		Spline();
		bool init(std::vector<double> x, std::vector<double> y);	// the vector size sets the spline order
		bool initAxis(std::vector<double> x);	// initAxis + calcCoefs: two-step init, to reuse the axis
		bool calcCoefs(std::vector<double> y);
		double getVal(double x)const;
		bool getVal(std::vector<double> &data, std::vector<double> pos)const;
		bool matrixStatus(){return matrixOk;};
		bool coefsStatus(){return coefsOk;};
	private:
		bool matrixOk;
		bool coefsOk;
		SquareMatrix M;
		std::vector<double> coefs;
	};
}

#endif // _SPLINE_H_