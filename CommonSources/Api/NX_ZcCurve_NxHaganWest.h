#ifndef __NX_ZCCURVE_NXHAGANWEST_H__
#define __NX_ZCCURVE_NXHAGANWEST_H__

#include <cmath>
#include "NX_Error.h"
#include <algorithm>
#include <string>
#include <vector>

#include "NX_Date.h"
#include "NX_DiscountLoc_ZcCurve.h"

namespace NitroX
{
	class NxMonotoneConvex
	{
	private:
		class TermValuePair
		{
		public:
			double term;
			double value;
			bool operator<(const TermValuePair& that)const{return this->term<that.term;} ;
		};

		int nbTerms;
		std::vector<double> fDiscrete;
		std::vector<double> dTerms;
		std::vector<double> dValues;
		std::vector<double> dInterpolantAtNode;
		std::vector<double> f;
		bool calibDone;

		double Min(double a, double b)
		{
			if(a<b)return a;
			return b;
		};

		double Max(double a, double b)
		{
			if(a>b)return a;
			return b;
		};

		double Collar(double a, double b, double c)
		{
			return Max(a,Min(b,c));
		};

		// Hagan-West step 3 bounds a node forward so the interpolant cannot
		// change sign inside the intervals touching that node. Each adjacent
		// interval, with discrete forward fd, constrains f to lie between 0
		// and 2*fd; this returns the intersection of the one or two such
		// constraints:
		//     both fd >= 0 : [0, 2*std::min(fd)]   <- what the original code did
		//     both fd <= 0 : [2*std::max(fd), 0]
		//     mixed signs  : {0}
		// The original clamped unconditionally into [0, 2*fd], which collapses
		// to {0} for every node as soon as forwards go negative.
		// An endpoint has a single adjacent interval: pass its fd twice.
		double SignAwareBound(double value, double fdLeft, double fdRight)
		{
			if(fdLeft >= 0.0 && fdRight >= 0.0)
				return Collar(0.0, value, 2.0 * Min(fdLeft, fdRight));
			if(fdLeft <= 0.0 && fdRight <= 0.0)
				return Max(2.0 * Max(fdLeft, fdRight), Min(value, 0.0));
			return 0.0;
		};

		int LastIndex(double term)const
		{
			int i;
			for(i=0;i<nbTerms-1;++i)
			{
				if(term<dTerms[i])
				{
					if(i==0)
						return 0;
					else
						return i-1;
				}
			}
			return nbTerms-2;
		};

	public:
		// Whether step 3 bounds the node forwards. Spread and deviation curves
		// (e.g. NxOisShape::mDevZc) straddle zero by construction and must use
		// NoCollar: a sign-preserving bound would pin their nodes to 0 at every
		// crossing.
		enum CollarMode
		{
			SignAwareCollar = 0,
			NoCollar = 1
		};

		bool FiEstimates(const std::vector<double> &termsArg, const std::vector<double> &valuesArg, bool inputsAreForwards = false, CollarMode collarMode = SignAwareCollar)
		{
			calibDone = false;
			nbTerms = termsArg.size();
			if(nbTerms != (int)valuesArg.size())
			{
				std::string errMsg = "Error : NxHaganWest::FiEstimates -> terms and values vector should have the same size.";
				throw NitroX::Error(errMsg);
			}
			// sort in ascending terms
			std::vector<TermValuePair> termValuePairs(0);
			std::vector<double> terms(nbTerms);
			std::vector<double> values(nbTerms);
			int i;
			TermValuePair tmpPair;
			for(i=0;i<nbTerms;++i)
			{
				tmpPair.term=termsArg[i];
				tmpPair.value=valuesArg[i];
				termValuePairs.push_back(tmpPair);
			}
			std::sort(termValuePairs.begin(), termValuePairs.end());
			for(i=0;i<nbTerms;++i)
			{
				terms[i]=termValuePairs[i].term;
				values[i]=termValuePairs[i].value;
			}
			
			//extend the curve to time 0, for the purpose of calculating forward at time 1
			// Reason: assign, not resize -- resize(1, 0.0) keeps element 0 of a
			// previous fit, so a recalibrated object would carry stale state.
			dTerms.assign(1,0.0);
			dValues.assign(1,0.0);
			if(nbTerms<1)return calibDone;

			if(terms[0]==0.0)
			{
				dTerms = terms;
				dValues = values;
			}
			else
			{
				dValues[0] = values[0];
				for(i=0;i<nbTerms;++i)
				{
					dTerms.push_back(terms[i]);
					dValues.push_back(values[i]);
				}
				nbTerms = dTerms.size();	
			}

			dInterpolantAtNode.assign(1,dValues[0]);
			//step 1
			if(inputsAreForwards)
			{
				fDiscrete = dValues;
				double termRate = 0.0;
				for(i=1;i<nbTerms;++i)
				{
					termRate += fDiscrete[i] * (dTerms[i]-dTerms[i-1]);
					dInterpolantAtNode.push_back(termRate / dTerms[i]);
				}
			}
			else
			{
				fDiscrete.assign(1,0.0);
				for(i=1;i<nbTerms;++i)
				{
					fDiscrete.push_back((dTerms[i]*dValues[i]-dTerms[i-1]*dValues[i-1])/(dTerms[i]-dTerms[i-1]));
					dInterpolantAtNode.push_back(dValues[i]);
				}
			}

			// One pillar (or one node at t = 0) is a flat curve. Step 3 below
			// builds f[0] from f[1] and f[1] from f[0]: with no interior node
			// that reads an unset value (3 % would come out as 3.56 % at
			// t = 0.5), and with a single node at 0 it indexes past the end.
			if(nbTerms <= 2)
			{
				const double flat = (nbTerms == 2) ? fDiscrete[1] : dValues[0];
				if(nbTerms == 1)
					fDiscrete.assign(1, flat);
				f.assign(nbTerms, flat);
				calibDone = true;
				return calibDone;
			}

			//step 2
			f.assign(nbTerms,0.0);
			for(i=1;i<nbTerms-1;++i)
			{
				f[i]=((dTerms[i]-dTerms[i-1])/(dTerms[i+1]-dTerms[i-1])*fDiscrete[i+1] + (dTerms[i+1]-dTerms[i])/(dTerms[i+1]-dTerms[i-1])*fDiscrete[i]);
			}

			//step 3
			// Evaluation order is deliberate and unchanged: f[0] is built from
			// the raw step-2 f[1], the interior nodes are then bounded, and
			// f[nbTerms-1] is built from the already-bounded f[nbTerms-2].
			// The interior loop must include node nbTerms-2, or the last
			// interior node is left unbounded.
			f[0] = fDiscrete[1] - 0.5 * (f[1]-fDiscrete[1]);
			if(collarMode == SignAwareCollar)
				f[0] = SignAwareBound(f[0], fDiscrete[1], fDiscrete[1]);

			if(collarMode == SignAwareCollar)
				for(i=1; i<nbTerms-1;++i)f[i] = SignAwareBound(f[i], fDiscrete[i], fDiscrete[i+1]);

			f[nbTerms-1] = fDiscrete[nbTerms-1]-0.5*(f[nbTerms-2]-fDiscrete[nbTerms-1]);
			if(collarMode == SignAwareCollar)
				f[nbTerms-1] = SignAwareBound(f[nbTerms-1], fDiscrete[nbTerms-1], fDiscrete[nbTerms-1]);

			calibDone = true;
			return calibDone;
		};

		double Interpolant(double term)const
		{
			if(term<=0.0)return f[0];
			if(term>dTerms[nbTerms-1])
			{
				double res = Interpolant(dTerms[nbTerms-1]) * dTerms[nbTerms-1] / term + Forward(dTerms[nbTerms-1]) * (1 - dTerms[nbTerms-1] / term);
				return 	res;
			}
			
			int i = LastIndex(term);
			double x = (term-dTerms[i])/(dTerms[i+1]-dTerms[i]);
			double g0 = f[i]-fDiscrete[i+1];
			double g1 = f[i+1]-fDiscrete[i+1];
			double G;
			
			if(x==0.0 || x==1.0)
				G = 0.0;
			else
			{
				if( ( g0<0 && -0.5*g0<=g1 && g1<=-2*g0 ) || ( g0>0 && -0.5*g0>=g1 && g1>=-2*g0 ) )
				{
					//zone i
					G = g0 * (x - 2 * x * x + x * x * x) + g1 * (-(x * x) + x * x * x);
				}
				else
				{
					if( ( g0<0 && g1>-2*g0 ) || ( g0>0 && g1<-2*g0 ))
					{
						//zone ii
						double eta = (g1+2*g0)/(g1-g0);
						if(x<=eta)
						{
							G = g0 * x;
						}
						else
						{
							G = g0 * x + (g1 - g0) * pow(x - eta, 3.0) / pow(1 - eta,  2.0) / 3.0;
						}
					}
					else
					{
						if( ( g0>0 && g1<0 && g1>-0.5*g0 ) || ( g0<0 && g1>0 && g1<-0.5*g0 ) )
						{
							//zone iii
							double eta = 3*g1/(g1-g0);
							if(x<eta)
							{
								G = g1 * x - 1.0 / 3.0 * (g0 - g1) * (pow(eta - x, 3.0) / pow(eta, 2.0) - eta);
							}
							else
							{
								G = (2.0 / 3.0 * g1 + 1.0 / 3.0 * g0) * eta + g1 * (x - eta);
							}
						}
						else
						{
							if(g0==0.0 || g1==0.0)
							{
								G=0.0;
							}
							else
							{
								//zone iv
								double eta = g1/(g1+g0);
								double A = -g0*g1/(g0+g1);
								if(x<=eta)
								{
									G = A * x - 1.0 / 3.0 * (g0 - A) * (pow(eta - x,  3.0) / pow(eta, 2.0) - eta);
								}
								else
								{
									G = (2.0 / 3.0 * A + 1.0 / 3.0 * g0) * eta + A * (x - eta) + (g1 - A) / 3.0 * pow(x - eta, 3.0) / pow(1.0 - eta, 2.0);
								}
							}
						}
					}
				}
			}
			double res = 1.0 / term * (dTerms[i] * dInterpolantAtNode[i] + (term - dTerms[i]) * fDiscrete[i + 1] + (dTerms[i + 1] - dTerms[i]) * G);
			return res;
		};

		double Forward(double term)const
		{
			if(!calibDone)return 0.0;
			if(term<=0)
			{
				return f[0]; 
			}
			else
			{
				if(term>dTerms[nbTerms-1])
				{
					// Flat at the last node's forward, the forward the
					// zero-rate extrapolation in Interpolant implies.
					return f[nbTerms-1];
				}
				else
				{
					int i = LastIndex(term);
					double x = (term - dTerms[i]) / (dTerms[i + 1] - dTerms[i]);
					double g0 = f[i] - fDiscrete[i + 1];
					double g1 = f[i + 1] - fDiscrete[i + 1];
					double G;

					if(x==0)
					{
						G = g0;
					}
					else
					{
						if( (g0 < 0 && -0.5 * g0 <= g1 && g1 <= -2.0 * g0) || (g0 > 0 && -0.5 * g0 >= g1 && g1 >= -2 * g0) )
						{
							//zone (i)
							G = g0 * (1.0 - 4.0 * x + 3.0 * pow(x, 2.0)) + g1 * (-2 * x + 3 * pow(x, 2.0));
						}
						else
						{
							if((g0 < 0 && g1 > -2 * g0) || (g0 > 0 && g1 < -2 * g0))
							{
								//zone (ii)
								double eta = (g1 + 2.0 * g0) / (g1 - g0);
								if( x <= eta )
								{
									G = g0;
								}
								else
								{
									G = g0 + (g1 - g0) * pow(((x - eta) / (1 - eta)), 2.0);
								}
							}
							else
							{
								if((g0 > 0 && 0 > g1 && g1 > -0.5 * g0) || (g0 < 0 && 0 < g1 && g1 < -0.5 * g0))
								{
									//zone (iii)
									double eta = 3.0 * g1 / (g1 - g0);
									if (x < eta)
									{
										G = g1 + (g0 - g1) * pow((eta - x) / eta, 2.0);
									}
									else
									{
										G = g1;
									}
								}
								else
								{
									if(g0==0 || g1==0)
									{
										G=0.0;
									}
									else
									{
										//zone (iv)
										double eta = g1 / (g1 + g0);
										double A = -g0 * g1 / (g0 + g1);
										if(x <= eta)
										{
											G = A + (g0 - A) * pow((eta - x) / eta, 2.0);
										}
										else
										{
											G = A + (g1 - A) * pow((eta - x) / (1.0 - eta), 2.0);
										}
									}
								}
							}
						}
					}
					double res = G + fDiscrete[i+1];
					return res;
				}
			}
		};

	
	};
}

#endif /* ZCCURVE_NXHAGANWEST */