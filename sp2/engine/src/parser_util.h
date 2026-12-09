// Helpers shared by the parser's source files.
#pragma once
#include <limits.h>
#include <math.h>

// MSVC's __ftol: truncates, and anything out of range (or NaN) becomes
// INT_MIN, which the original relies on in a few range checks.
inline int ParserFtol(double d)
{
    if (!(d > -2147483649.0 && d < 2147483648.0)) return INT_MIN;
    return (int)d;
}

// The parser's random numbers use the MSVC generator so seeded layouts
// (the maps' MapRandom tag) come out as in the original.
void ParserSrand(unsigned int seed);
int ParserRand();

CString StripPath(CString s);
CString StripName(CString s);

// Size of the visible-quad lists Hunt_SizeBuffers allocates.
inline int ParserQuadCapacity(int terrainDist)
{
    double r = (double)(terrainDist / 2 + 4);
    return (int)ceil(r * r * 3.141592 / 3.79999995);
}
