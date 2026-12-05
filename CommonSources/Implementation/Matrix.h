#ifndef _MATRIX_H_
#define _MATRIX_H_

#include <vector>


using namespace std;

namespace NitroX
{
	class Matrix	//this class is for standard rectangular matrix
	{
	public:
		Matrix();
		Matrix(int nbRows, int nbCols);
		Matrix(int nbRows, int nbCols, vector<double> values);	//matrix has to be flattenned in rows

		void reset(int nbRows, int nbCols);
		void reset(int nbRows, int nbCols, vector<double> values);	//matrix has to be flattenned in rows

		int getNbRows()const;
		int getNbCols()const;

		void writeVal(int row, int col, double value);
		double readVal(int row, int col)const;

		void writeRow(int row, vector<double> values);
		vector<double> readRow(int row)const;

		void writeCol(int col, vector<double> values);
		vector<double> readCol(int col)const;

		Matrix transpose()const;
		std::vector<double> getFlattennedData()const{return this->data;};

		void fillZeros(vector<double> rowAxis, char rowInterp, vector<double> colAxis, char colInterp);
		static double interpol(double x, double x1, double x2, double y1, double y2, char interp);

		

	private :
		int nbRows, nbCols;
		vector<double> data;

		void nonZeroInterval(vector<double>& axis, int& left, int& right, int missingIndex, vector<double> zerocheck);
	};


	class SquareMatrix
	{
	public:
		SquareMatrix();
		SquareMatrix(int size);
		SquareMatrix(int size, vector<double> values);	//matrix has to be flattenned in rows
		
		void reset(int size);
		void reset(int size, vector<double> values);	//matrix has to be flattenned in rows
			
		int size()const;

		void writeVal(int row, int col, double value);
		double readVal(int row, int col)const;
		
		void writeRow(int row, vector<double> values);
		vector<double> readRow(int row)const;

		void writeCol(int col, vector<double> values);
		vector<double> readCol(int col)const;

		std::vector<double> getFlattennedData()const{return this->data;};

		bool invert();
				
	private :
		int dim;
		vector<double> data;	
	};

	// vector operators
	vector<double> operator* (const double r, const vector<double> &v);		// scalar * vector
	double operator* (const vector<double> &v1, const vector<double> &v2);		// dot product

	// matrix operators

	Matrix operator* (const double &r, const Matrix &m);					// scalar * matrix
	vector<double> operator* (const Matrix &m, const vector<double> &v);	// matrix * vector
	Matrix operator* (const Matrix &m1, const Matrix &m2);					// matrix * matrix 


	// square matrix operators
	SquareMatrix operator* (const double &r, const SquareMatrix &m);			// scalar * matrix
	vector<double> operator* (const SquareMatrix &m, const vector<double> &v);	// matrix * vector
	SquareMatrix operator* (const SquareMatrix &m1, const SquareMatrix &m2);	// matrix * matrix

	// gradient helper
	vector<double> newGradientInputs(vector<double> target, vector<double> inputs, vector<double> outputs, SquareMatrix matrixDerivees);
}
#endif // _MATRIX_H_