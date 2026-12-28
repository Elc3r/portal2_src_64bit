// Shared by the macOS and Linux ToGL matrix types.
#pragma once

inline D3DXMATRIX D3DXMATRIX::operator*( const D3DXMATRIX &rhs ) const
{
	D3DXMATRIX result;
	for ( int i = 0; i < 4; ++i )
	{
		for ( int j = 0; j < 4; ++j )
		{
			result.m[i][j] = m[i][0] * rhs.m[0][j] + m[i][1] * rhs.m[1][j]
			               + m[i][2] * rhs.m[2][j] + m[i][3] * rhs.m[3][j];
		}
	}
	return result;
}

TOGL_INTERFACE D3DXINLINE D3DXMATRIX *D3DXMatrixMultiply( D3DXMATRIX *out, const D3DXMATRIX *lhs, const D3DXMATRIX *rhs )
{
	// Compute the whole product before writing, as out may alias either input.
	*out = *lhs * *rhs;
	return out;
}

inline D3DXMATRIX::operator FLOAT* ()
{
	return &m[0][0];
}

inline float& D3DXMATRIX::operator()( int row, int column )
{
	return m[row][column];
}

inline const float& D3DXMATRIX::operator()( int row, int column ) const
{
	return m[row][column];
}
