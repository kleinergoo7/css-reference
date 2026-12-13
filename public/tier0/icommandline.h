//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//===========================================================================//

#ifndef TIER0_ICOMMANDLINE_H
#define TIER0_ICOMMANDLINE_H
#ifdef _WIN32
#pragma once
#endif

#include "tier0/platform.h"


//-----------------------------------------------------------------------------
// Purpose: Interface to engine command line
//
// Declaration order matches the retail libtier0 CCommandLine vtable
// (slots 0-17, verified 2026-12-13 by census): HasParm sits at slot 14
// (after ParmValueByIndex), and slots 15-17 are the argv-array accessor
// plus the bool-parameterized CreateCmdLine workers that slots 0/1
// thunk into. The previous harness header declared HasParm at slot 4,
// shifting slots >=4 by one vs retail (cross-lib dispatch broke there).
//-----------------------------------------------------------------------------
abstract_class ICommandLine
{
public:
	virtual void		CreateCmdLine( const char *commandline ) = 0;
	virtual void		CreateCmdLine( int argc, char **argv ) = 0;
	virtual const char	*GetCmdLine( void ) const = 0;

	// Check whether a particular parameter exists
	virtual	const char	*CheckParm( const char *psz, const char **ppszValue = 0 ) const = 0;
	virtual void		RemoveParm( const char *parm ) = 0;
	virtual void		AppendParm( const char *pszParm, const char *pszValues ) = 0;

	// Returns the argument after the one specified, or the default if not found
	virtual const char	*ParmValue( const char *psz, const char *pDefaultVal = 0 ) const = 0;
	virtual int			ParmValue( const char *psz, int nDefaultVal ) const = 0;
	virtual float		ParmValue( const char *psz, float flDefaultVal ) const = 0;

	// Gets at particular parameters
	virtual int			ParmCount() const = 0;
	virtual int			FindParm( const char *psz ) const = 0;	// Returns 0 if not found.
	virtual const char* GetParm( int nIndex ) const = 0;

	// copies the string passwed
	virtual void		SetParm( int nIndex, char const *pNewParm ) =0;

	virtual const char *ParmValueByIndex( int nIndex, const char *pDefaultVal = 0 ) const = 0;

	// A bool return of whether param exists, useful for just checking if param that is just a flag is set
	virtual bool		HasParm( const char *psz ) const = 0;

	// Retail slot 15: returns the argv array member (name inferred; slot
	// verified @0xc810 returns this+0x18, the m_ppParms array).
	virtual char		**GetArgv() = 0;

	// Retail slots 16/17: bool-parameterized workers (slots 0/1 thunk
	// into them with true). Bool gates @-file expansion (slot 16).
	virtual void		CreateCmdLine( const char *commandline, bool bLoadFromFile ) = 0;
	virtual void		CreateCmdLine( int argc, char **argv, bool bLoadFromFile ) = 0;
};

//-----------------------------------------------------------------------------
// Gets a singleton to the commandline interface
// NOTE: The #define trickery here is necessary for backwards compat:
// this interface used to lie in the vstdlib library.
//-----------------------------------------------------------------------------
PLATFORM_INTERFACE ICommandLine *CommandLine_Tier0();

#if !defined( VSTDLIB_BACKWARD_COMPAT )
#define CommandLine CommandLine_Tier0
#endif

#endif // TIER0_ICOMMANDLINE_H
