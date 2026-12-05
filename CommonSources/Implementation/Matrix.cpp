#include "Matrix.h"
#include "NX_Error.h"

#include <string>
#include <vector>
#include <cmath>

#include "inv.h"

// Matrix methods

namespace NitroX
{
	double Matrix::interpol(double x, double x1, double x2, double y1, double y2, char interp)
	{
		int interpoltype = 1;
		if(interp == 'l')interpoltype = 1;
		if(interp == 's')interpoltype = 2;
		if(interp == 't')interpoltype = 3;
		
		if(x1==x2) return y1;	// single point: avoid dividing by zero
		if(y1==y2) return y1;

		double y = 0;
		switch(interpoltype)
		{
		case 1:
			y = y1 + (x-x1) * (y2-y1) / (x2-x1);
			break;

		case 2:
			y = (sqrt(x2) * (x1 - x) * y2 + sqrt(x1) * (x - x2) * y1) / (sqrt(x2) * (x1 - x) + sqrt(x1) * (x - x2));
			break;
		case 3:
			if(x==0.0) return 0.0;
			y = (x1*y1 + (x-x1) * (x2*y2-x1*y1) / (x2-x1))/x;
			break;
		}
		return y;
	}

	Matrix::Matrix()
	{
		this->reset(0,0);
	}

	Matrix::Matrix(int nbRows, int nbCols)
	{
		this->reset(nbRows, nbCols);
	}

	Matrix::Matrix(int nbRows, int nbCols, std::vector<double> values)
	{
		this->reset(nbRows, nbCols, values);
	}

	void Matrix::reset(int nbRows, int nbCols)
	{
		if(nbRows<0)throw NitroX::Error("Matrix Error -> Matrix::reset(int rowSize, colSize) -> nbRows<0");
		if(nbCols<0)throw NitroX::Error("Matrix Error -> Matrix::reset(int rowSize, colSize) -> nbCols<0");

		this->nbRows = nbRows;
		this->nbCols = nbCols;
		this->data.resize(nbRows*nbCols);
	}

	void Matrix::reset(int nbRows, int nbCols, std::vector<double> values)
	{
		this->reset(nbRows, nbCols);

		if(static_cast<size_t>(nbRows) * static_cast<size_t>(nbCols) != values.size())throw NitroX::Error("Matrix Error -> Matrix::reset(int size, std::vector<double> values) -> rows*cols != values.size()");

		this->data = values;
	}

	int Matrix::getNbRows()const
	{
		return this->nbRows;
	}

	int Matrix::getNbCols()const
	{
		return this->nbCols;
	}

	void Matrix::writeVal(int row, int col, double value)
	{
		if(row<0)throw NitroX::Error("Matrix Error -> Matrix::writeVal(int row, int col, double value) -> row<0");
		if(col<0)throw NitroX::Error("Matrix Error -> Matrix::writeVal(int row, int col, double value) -> col<0");
		if(row>=this->nbRows)throw NitroX::Error("Matrix Error -> Matrix::writeVal(int row, int col, double value) -> row >= rows");
		if(col>=this->nbCols)throw NitroX::Error("Matrix Error -> Matrix::writeVal(int row, int col, double value) -> col >= cols");

		this->data[row*nbCols+col]=value;
	}

	double Matrix::readVal(int row, int col)const
	{
		if(row<0)throw NitroX::Error("Matrix Error -> Matrix::readVal(int row, int col) -> row<0");
		if(col<0)throw NitroX::Error("Matrix Error -> Matrix::readVal(int row, int col) -> col<0");
		if(row>=this->nbRows)throw NitroX::Error("Matrix Error -> Matrix::readVal(int row, int col) -> row >= rows");
		if(col>=this->nbCols)throw NitroX::Error("Matrix Error -> Matrix::readVal(int row, int col) -> col >= cols");
		
		return this->data[row*nbCols+col];
	}

	void Matrix::writeRow(int row, std::vector<double> values)
	{
		if(row<0)throw NitroX::Error("Matrix Error -> Matrix::writeRow(int row, std::vector<double> values) -> row<0");
		if(row>=this->nbRows)throw NitroX::Error("Matrix Error -> Matrix::writeRow(int row, std::vector<double> values) -> row >= rows");
		if (values.size() != static_cast<size_t>(nbCols))throw NitroX::Error("Matrix Error -> Matrix::writeRow(int row, std::vector<double> values) -> values.size()!=cols");

		int col;
		for(col=0;col<nbCols;col++)
			this->data[row*nbCols+col] = values[col];
	}

	vector<double> Matrix::readRow(int row)const
	{
		if(row<0)throw NitroX::Error("Matrix Error -> Matrix::readRow(int row) -> row<0");
		if(row>=this->nbRows)throw NitroX::Error("Matrix Error -> Matrix::readRow(int row) -> row >= rows");

		vector<double> res(this->nbCols);
		int col;
		for(col=0;col<nbCols;col++)
			res[col] = this->data[row*nbCols+col];

		return res;
	}

	void Matrix::writeCol(int col, std::vector<double> values)
	{
		if(col<0)throw NitroX::Error("Matrix Error -> Matrix::writeCol(int col, std::vector<double> values) -> col<0");
		if(col>=this->nbCols)throw NitroX::Error("Matrix Error -> Matrix::writeCol(int col, std::vector<double> values) -> col >= cols");
		if (values.size() != static_cast<size_t>(nbRows))throw NitroX::Error("Matrix Error -> Matrix::writeCol(int col, std::vector<double> values) -> values.size()!=rows");

		int row;
		for(row=0;row<nbRows;row++)
			this->data[row*nbCols+col] = values[row];
	}

	vector<double> Matrix::readCol(int col)const
	{
		if(col<0)throw NitroX::Error("Matrix Error -> Matrix::readCol(int col) -> col<0");
		if(col>=this->nbCols)throw NitroX::Error("Matrix Error -> Matrix::readCol(int col) -> col >= cols");

		vector<double> res(this->nbRows);
		int row;
		for(row=0;row<nbRows;row++)
			res[row] = this->data[row*nbCols+col];

		return res;
	}

	Matrix Matrix::transpose()const
	{
		Matrix res(this->nbCols, this->nbRows);
		for(int i(0); i<this->nbRows; ++i)
		{
			res.writeCol(i, this->readRow(i));
		}
		return res;
	}


	void Matrix::nonZeroInterval(vector<double>& axis, int& left, int& right, int missingIndex, vector<double> zerocheck)
	{
		int i=0;
		int inf=0;
		int taille = axis.size();
		left = -1;
		for(i = missingIndex-1; i>=0; i--)
		{
			if(zerocheck[i] != 0.0)
			{
				left = i;
				break;
			}
		}
		right = -1;
		for(i = missingIndex+1; i<taille; i++)
		{
			if(zerocheck[i] != 0)
			{
				right = i;
				break;
			}
		}
	}

	void Matrix::fillZeros(vector<double> rowAxis, char rowInterp, vector<double> colAxis, char colInterp)
	{
		int i, j, c1, c2, r1, r2;
		int rows = rowAxis.size();
		int cols = colAxis.size();
		
		if(rows!=this->nbRows || cols != this->nbCols)throw NitroX::Error("Matrix Error -> Matrix::fillZeros(std::vector<double> rowAxis, std::string rowInterp, std::vector<double> colAxis, std::string colInterp) -> rows!=this->nbRows || cols != this->nbCols");
		double tmpVal;
		vector<double> zCheck;

		// two passes
		int nbpass = 0;
		// fill zeros by interpolating along rows first
		
		// the first pass differs slightly from the second (see the column step)
		Matrix originMatrix = *this;
		Matrix *sourceMatrix = &originMatrix;
		for(nbpass = 0; nbpass<2; nbpass++)
		{
			zCheck.resize(cols);
			for(i=0; i<rows; i++)
			{
				for(j=0; j<cols; j++)
					zCheck[j]=this->readVal(i,j);
				
				for(j=0; j<cols; j++)
				{
					if(readVal(i,j)==0.0)
					{
						this->nonZeroInterval(colAxis,c1, c2, j, zCheck);
						if(c1 != -1 && c2 != -1)
						{
							tmpVal = interpol(colAxis[j], colAxis[c1], colAxis[c2], this->readVal(i,c1), this->readVal(i,c2), colInterp);
							this->writeVal(i,j,tmpVal);
						}
					}
				}
			}
			
			// then fill by interpolating along columns.
			// On the first pass, columns read from originMatrix so they ignore values the row step just generated.
			zCheck.resize(rows);
			if(nbpass>0)sourceMatrix=this;
			for(j=0; j<cols; j++)
			{
				for(i=0; i<rows; i++)
				{
					zCheck[i]=sourceMatrix->readVal(i,j);
				}
				
				for(i=0; i<rows; i++)
				{
					
					if(this->readVal(i,j) == 0.0)
					{
						sourceMatrix->nonZeroInterval(rowAxis, r1, r2, i, zCheck);
						if(r1 != -1 && r2 != -1)
						{
							tmpVal = interpol(rowAxis[i], rowAxis[r1], rowAxis[r2], sourceMatrix->readVal(r1,j), sourceMatrix->readVal(r2,j), rowInterp);
							this->writeVal(i,j,tmpVal);
						}
					}
				}
			}
		}
	}

	// SquareMatrix methods

	SquareMatrix::SquareMatrix()
	{
		this->reset(0);
	}

	SquareMatrix::SquareMatrix(int size)
	{
		this->reset(size);
	}

	SquareMatrix::SquareMatrix(int size, std::vector<double> values)
	{
		this->reset(size, values);
	}

	void SquareMatrix::reset(int size)
	{
		if(size<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::reset(int size) -> size<0");

		this->dim = size;
		this->data.resize(dim*dim);
	}

	void SquareMatrix::reset(int size, std::vector<double> values)
	{
		this->reset(size);

		if(static_cast<size_t>(size) * static_cast<size_t>(size) != values.size())throw NitroX::Error("SquareMatrix Error -> SquareMatrix::reset(int size, std::vector<double> values) -> size*size != values.size()");

		this->data = values;
	}

	int SquareMatrix::size()const
	{
		return this->dim;
	}

	void SquareMatrix::writeVal(int row, int col, double value)
	{
		if(row<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeVal(int row, int col, double value) -> row<0");
		if(col<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeVal(int row, int col, double value) -> col<0");
		if(row>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeVal(int row, int col, double value) -> row >= dim");
		if(col>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeVal(int row, int col, double value) -> col >= dim");

		this->data[row*dim+col]=value;
	}

	double SquareMatrix::readVal(int row, int col)const
	{
		if(row<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readVal(int row, int col) -> row<0");
		if(col<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readVal(int row, int col) -> col<0");
		if(row>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readVal(int row, int col) -> row >= dim");
		if(col>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readVal(int row, int col) -> col >= dim");
		
		return this->data[row*dim+col];
	}

	void SquareMatrix::writeRow(int row, std::vector<double> values)
	{
		if(row<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeRow(int row, std::vector<double> values) -> row<0");
		if(row>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeRow(int row, std::vector<double> values) -> row >= dim");
		if (values.size() != static_cast<size_t>(dim))throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeRow(int row, std::vector<double> values) -> values.size()!=dim");

		int col;
		for(col=0;col<dim;col++)
			this->data[row*dim+col] = values[col];
	}

	vector<double> SquareMatrix::readRow(int row)const
	{
		if(row<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readRow(int row) -> row<0");
		if(row>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readRow(int row) -> row >= dim");

		vector<double> res(this->dim);
		int col;
		for(col=0;col<dim;col++)
			res[col] = this->data[row*dim+col];

		return res;
	}

	void SquareMatrix::writeCol(int col, std::vector<double> values)
	{
		if(col<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeCol(int col, std::vector<double> values) -> col<0");
		if(col>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeCol(int col, std::vector<double> values) -> col >= dim");
		if (values.size() != static_cast<size_t>(dim))throw NitroX::Error("SquareMatrix Error -> SquareMatrix::writeCol(int col, std::vector<double> values) -> values.size()!=dim");

		int row;
		for(row=0;row<dim;row++)
			this->data[row*dim+col] = values[row];
	}

	vector<double> SquareMatrix::readCol(int col)const
	{
		if(col<0)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readCol(int col) -> col<0");
		if(col>=this->dim)throw NitroX::Error("SquareMatrix Error -> SquareMatrix::readCol(int col) -> col >= dim");

		vector<double> res(this->dim);
		int row;
		for(row=0;row<dim;row++)
			res[row] = this->data[row*dim+col];

		return res;
	}

	bool SquareMatrix::invert()
	{
		switch(this->dim)
		{
			case 0: case 1:
				return true;
				break;
			case 2:	// 2x2: closed form via cofactors and determinant
				{
				double a=this->data[0];
				double b=this->data[1];
				double c=this->data[2];
				double d=this->data[3];
				double det = a*d-b*c;
				
				if( det == 0)return false; // singular matrix
				data[0] = d/det;
				data[1] = -b/det;
				data[2] = -c/det;
				data[3] = a/det;
				return true;
				}
				break;


			case 3:	// 3x3: closed form via cofactors and determinant
				{
				double a=this->data[0];
				double b=this->data[1];
				double c=this->data[2];
				double d=this->data[3];
				double e=this->data[4];
				double f=this->data[5];
				double g=this->data[6];
				double h=this->data[7];
				double i=this->data[8];
				double det = a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);

				if( det == 0)return false; // singular matrix

				data[0] = (e*i-f*h)/det;
				data[1] = (c*h-b*i)/det;
				data[2] = (b*f-c*e)/det;
				data[3] = (f*g-d*i)/det;
				data[4] = (a*i-c*g)/det;
				data[5] = (c*d-a*f)/det;
				data[6] = (d*h-e*g)/det;
				data[7] = (b*g-a*h)/det;
				data[8] = (a*e-b*d)/det;
				return true;
				}
				break;

			default:	// dimension > 3: LU decomposition
				{
					// library LU inversion: plain Gaussian elimination is not stable enough for splines above quadratic
					bool res = true;
					ap::real_2d_array tmpdata;
					tmpdata.setbounds( 0, dim-1, 0, dim-1 );
					int i;
					int j;
					for(i=0; i<dim; i++)
					{
						for(j=0; j<dim; j++)
							tmpdata(i,j)=data[i*dim+j];
					}
					res = rmatrixinverse(tmpdata, dim);
					
					// copy the result back only if the inversion succeeded
					if(res)
					{
						for(i=0; i<dim; i++)
						{
							for(j=0; j<dim; j++)
								data[i*dim+j] = tmpdata(i,j);
						}
					}
					return res;
				}
		}
	}

	// vector operators

	vector<double> operator* (const double r, const vector<double> &v)
	{
		int dim = v.size();
		vector<double> res(dim);
		
		int i;
		for(i=0;i<dim;i++)
			res[i]= r * v[i];
		return res;
	}

	vector<double> operator+ (vector<double> &v1, vector<double> &v2)
	{
		int dim = v1.size();

		if(dim != (int)v2.size())throw NitroX::Error("SquareMatrix Error -> double operator+ (vector<double> &v1, vector<double> &v2) -> v1.size() != v2.size()");
		vector<double> res(dim);
		int i;
		for(i=0;i<dim;i++)
			res[i] = v1[i] + v2[i];
		return res;
	}

	vector<double> operator- (vector<double> &v1, vector<double> &v2)
	{
		int dim = v1.size();

		if(dim != (int)v2.size())throw NitroX::Error("SquareMatrix Error -> double operator- (vector<double> &v1, vector<double> &v2) -> v1.size() != v2.size()");
		vector<double> res(dim);
		int i;
		for(i=0;i<dim;i++)
			res[i] = v1[i] - v2[i];
		return res;
	}


	double operator* (const vector<double> &v1, const vector<double> &v2)
	{
		int dim = v1.size();

		if(dim != (int)v2.size())throw NitroX::Error("SquareMatrix Error -> double operator* (vector<double> &v1, vector<double> &v2) -> v1.size() != v2.size()");
		
		double res = 0;
		int i;
		for(i=0;i<dim;i++)
			res += v1[i] * v2[i];
		return res;
	}

	// matrix operators

	Matrix operator* (const double &r, const Matrix &m)
	{
		int rows = m.getNbRows();
		int cols = m.getNbCols();

		Matrix res(rows, cols);
		int row;
		for(row=0;row<rows;row++)
			res.writeRow(row, r * m.readRow(row));

		return res;
	}

	vector<double> operator* (const Matrix &m, const vector<double> &v)
	{
		int cols = v.size();
		if(cols != m.getNbCols())throw NitroX::Error("Matrix Error -> vector<double> operator* (Matrix &m, vector<double> &v) -> v.size() != m.colSize()");
		
		int rows = m.getNbRows();
		vector<double> res(rows,0);
		int row;
		for(row=0; row<rows; row++)
			res[row] = v * m.readRow(row);
		
		return res;
	}

	Matrix operator* (const Matrix &m1, const Matrix &m2)
	{
		if(m2.getNbRows() != m1.getNbCols())throw NitroX::Error("Matrix Error -> Matrix operator* (const Matrix &m1, const Matrix &m2) -> m2.rowSize() != m1.colSize()");

		int rows = m1.getNbRows();
		int cols = m2.getNbCols();

		Matrix res(rows, cols);
		int col;
		for(col=0;col<cols;col++)
			res.writeCol(col, m1 * m2.readCol(col)); 
		return res;
	}

	// square matrix operators

	SquareMatrix operator* (const double &r, const SquareMatrix &m)
	{
		int dim = m.size();
		SquareMatrix res(dim);
		int row;
		for(row=0;row<dim;row++)
			res.writeRow(row, r * m.readRow(row));

		return res;
	}

	vector<double> operator* (const SquareMatrix &m, const vector<double> &v)
	{
		int dim = v.size();
		if(dim != m.size())throw NitroX::Error("SquareMatrix Error -> vector<double> operator* (const SquareMatrix &m, const vector<double> &v) -> v.size() != m.size()");
		
		vector<double> res(dim,0);
		int row;

		for(row=0; row<dim; row++)
			res[row] = v * m.readRow(row);
		
		return res;
	}

	SquareMatrix operator* (const SquareMatrix &m1, const SquareMatrix &m2)
	{
		int dim = m1.size();
		if(dim != m2.size())throw NitroX::Error("SquareMatrix Error -> SquareMatrix operator* (const SquareMatrix &m1, const SquareMatrix &m2) -> m1.size() != m2.size()");

		SquareMatrix res(dim);
		vector<double> tmpVect(dim,0);
		int col;
		for(col=0;col<dim;col++)
			res.writeCol(col, m1 * m2.readCol(col)); 
		return res;
	}


	// gradient helper
	vector<double> gradientNewInputs(vector<double> target, vector<double> inputs, vector<double> outputs, SquareMatrix matrixDerivees)
	{
		vector<double> res(target.size());
		vector<double> ecarts(target.size());
		ecarts = target - outputs;
		matrixDerivees.invert();
		res = matrixDerivees * ecarts;
		res = res + inputs;
		return res;
	}
}