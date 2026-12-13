//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: trktool file-path case-resolution interposers (__wrap_*/__real_*).
//
// Reconstruction from retail engine.so / bugreporter_filequeue.so
// (identical 29-symbol sets in both), decompiled 2026-12-13 with
// rz-ghidra pdg + r2 pdc cross-checks. These are NOT file trackers:
// each wrap optionally rewrites its path argument to the on-disk
// case spelling (lowercase attempt, then per-component directory
// descent) when the ENABLE_PATHMATCH environment variable is set,
// and forwards to the real libc function. With the env var unset
// every wrap is a transparent pass-through.
//
// The TU is compiled into engine.so and libbugreporter_filequeue.so
// only (retail duplication); both targets link with --wrap=<each>
// so their internal references bind to the wraps. Forwarders call
// __real_* which the static linker resolves to libc (matching
// retail's zero-__real_ dynsym shape).
//
// Verified residuals (2026-12-13 disasm pass): access() mode is F_OK
// (esi=0) at both resolver callsites; DBG branch is
// strcasestr(envValue, path) + fprintf(path, envValue) — note the
// reversed haystack order vs intuition. All 7 DBG_PATHMATCH traces
// (Lowered/Matched/Unmatched/Breaking + 3 Descend traces) ported
// with retail formats/guards; placement of Lowered inferred from
// control flow (formats/args register-verified).

#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <strings.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <utime.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/mount.h>

// __real_* forwarders (resolved to libc by --wrap at static link)
extern "C" {
FILE *__real_fopen(const char *path, const char *mode);
FILE *__real_fopen64(const char *path, const char *mode);
FILE *__real_freopen(const char *path, const char *mode, FILE *stream);
int __real_open(const char *path, int flags, ...);
int __real_open64(const char *path, int flags, ...);
int __real___xstat(int ver, const char *path, struct stat *buf);
int __real___xstat64(int ver, const char *path, struct stat64 *buf);
int __real___lxstat(int ver, const char *path, struct stat *buf);
int __real___lxstat64(int ver, const char *path, struct stat64 *buf);
int __real_scandir(const char *dir, struct dirent ***namelist,
	int (*filter)(const struct dirent *),
	int (*compar)(const struct dirent **, const struct dirent **));
DIR *__real_opendir(const char *name);
char *__real_realpath(const char *path, char *resolved);
int __real_mkdir(const char *path, mode_t mode);
int __real_mkfifo(const char *path, mode_t mode);
int __real_mount(const char *source, const char *target, const char *fstype, unsigned long flags, const void *data);
int __real_rename(const char *oldpath, const char *newpath);
int __real_link(const char *oldpath, const char *newpath);
int __real_symlink(const char *target, const char *linkpath);
int __real_unlink(const char *path);
int __real_rmdir(const char *path);
int __real_chmod(const char *path, mode_t mode);
int __real_chown(const char *path, uid_t owner, gid_t group);
int __real_lchown(const char *path, uid_t owner, gid_t group);
int __real_utime(const char *path, const struct utimbuf *times);
int __real_utimes(const char *path, const struct timeval times[2]);
int __xmknod(int ver, const char *path, mode_t mode, dev_t *dev);
}

namespace {

//-----------------------------------------------------------------------------
// Env gates (cached lazily, mirroring retail statics)
//-----------------------------------------------------------------------------
bool PathMatch_GetEnabled()
{
	static const char *s_pEnablePathMatch = NULL;
	static bool s_bInit = false;
	if ( !s_bInit )
	{
		s_bInit = true;
		s_pEnablePathMatch = getenv( "ENABLE_PATHMATCH" );
	}
	return s_pEnablePathMatch != NULL;
}

const char *PathMatch_GetDebugPattern()
{
	static const char *s_pDbgPathMatch = NULL;
	static bool s_bInit = false;
	if ( !s_bInit )
	{
		s_bInit = true;
		s_pDbgPathMatch = getenv( "DBG_PATHMATCH" );
	}
	return s_pDbgPathMatch;
}

bool PathMatch_GetDebugEnabled()
{
	return PathMatch_GetDebugPattern() != NULL;
}

//-----------------------------------------------------------------------------
// Recursive per-component case correction. Returns true when the path
// (with rewritten component spelling) is considered matched.
//-----------------------------------------------------------------------------
bool DescendCaseMatch( char *buf, size_t offset, bool writable, int depth )
{
	if ( PathMatch_GetDebugEnabled() )
	{
		fprintf( stderr, "(%zu) Descend: %s, (%s), %s\n", (size_t)depth, buf, buf + offset, writable ? "true" : "false " );
	}

	// Retail offset semantics: offset points at the '/' preceding the
	// component (or 0 at depth 0); component starts just past it.
	const size_t compOff = ( buf[offset] == '/' ) ? offset + 1 : offset;

	// Find end of the component starting at compOff.
	char *slash = strchr( buf + compOff, '/' );
	const bool bLast = ( slash == NULL );
	const size_t end = bLast ? strlen( buf ) : (size_t)( slash - buf );

	// Temporarily terminate at the slash so buf is the prefix path.
	char savedSlash = 0;
	if ( slash )
	{
		savedSlash = *slash;
		*slash = '\0';
	}
	const bool bPrefixExists = ( access( buf, F_OK ) == 0 );
	if ( slash )
	{
		*slash = savedSlash;
	}

	if ( bPrefixExists )
	{
		if ( bLast )
			return true;
		if ( DescendCaseMatch( buf, end, writable, depth + 1 ) )
			return true;
		// Fall through to case correction of this component.
	}

	// Parent directory whose listing may contain a case-variant spelling.
	char parentBuf[512];
	const char *pParent;
	if ( compOff == 0 )
	{
		pParent = ( buf[0] == '/' ) ? "/" : ".";
	}
	else
	{
		size_t nParent = compOff - 1; // strip trailing '/'
		if ( nParent >= sizeof( parentBuf ) )
			nParent = sizeof( parentBuf ) - 1;
		memcpy( parentBuf, buf, nParent );
		parentBuf[nParent] = '\0';
		pParent = ( nParent == 0 ) ? "/" : parentBuf;
	}

	// Wanted component, NUL-terminated for comparison.
	savedSlash = 0;
	if ( slash )
	{
		savedSlash = *slash;
		*slash = '\0';
	}
	const char *pWanted = buf + compOff;

	DIR *pDir = opendir( pParent );
	bool bMatched = false;
	if ( pDir )
	{
		struct dirent *pEntry;
		while ( ( pEntry = readdir( pDir ) ) != NULL )
		{
			if ( PathMatch_GetDebugEnabled() )
			{
				fprintf( stderr, "\t(%zu) comparing %s with %s\n", (size_t)depth, pEntry->d_name, pWanted );
			}
			if ( strcasecmp( pEntry->d_name, pWanted ) == 0 && strcmp( pEntry->d_name, pWanted ) != 0 )
			{
				// Same length (case-insensitive equality): rewrite in place.
				memcpy( buf + compOff, pEntry->d_name, strlen( pEntry->d_name ) );
				bMatched = true;
				break;
			}
		}
		closedir( pDir );
	}
	if ( PathMatch_GetDebugEnabled() && !bMatched && !bLast )
	{
		fprintf( stderr, "(%zu) readdir failed to find '%s' in '%s'\n", (size_t)depth, pWanted, buf );
	}
	if ( slash )
	{
		*slash = savedSlash;
	}

	if ( bMatched )
	{
		if ( bLast )
			return true;
		return DescendCaseMatch( buf, end, writable, depth + 1 );
	}

	// Nonexistent final component counts as matched only when writable.
	return bLast && writable;
}

//-----------------------------------------------------------------------------
// ResolvePath: returns 0 = use original path, 1 = lowered copy exists
// (*out set), 2 = descend matched (*out set), 3 = no match (*out NULL).
// On 1/2, *out points at buf (len < bufSize) or a strdup heap copy.
//-----------------------------------------------------------------------------
int ResolvePath( const char *path, const char **out, bool writable, char *buf, size_t bufSize )
{
	if ( !PathMatch_GetEnabled() )
		return 0;

	*out = NULL;

	if ( access( path, F_OK ) == 0 )
		return 0;

	const size_t len = strlen( path );
	char *copy;
	if ( len < bufSize )
	{
		copy = buf;
		memcpy( copy, path, len + 1 );
	}
	else
	{
		copy = strdup( path );
		if ( !copy )
			return 3;
	}

	// Lowercase the copy in place (length unchanged).
	for ( size_t i = 0; i < len; ++i )
	{
		if ( copy[i] >= 'A' && copy[i] <= 'Z' )
			copy[i] = copy[i] - 'A' + 'a';
	}

	if ( access( copy, F_OK ) == 0 )
	{
		if ( PathMatch_GetDebugEnabled() )
		{
			fprintf( stderr, "Lowered '%s' -> '%s'\n", path, copy );
		}
		*out = copy;
		return 1;
	}

	if ( writable )
	{
		// Restore original-case basename onto lowercased directory.
		const char *pSlash = strrchr( path, '/' );
		if ( pSlash )
		{
			const size_t baseOff = (size_t)( pSlash - path ) + 1;
			if ( baseOff < len )
				memcpy( copy + baseOff, path + baseOff, len - baseOff );
		}
	}

	const char *pDbg = PathMatch_GetDebugPattern();
	if ( pDbg && strcasestr( pDbg, path ) )
	{
		fprintf( stderr, "Breaking '%s' in '%s'\n", path, pDbg );
		__asm__ volatile( "int3" );
	}

	if ( DescendCaseMatch( copy, 0, writable, 0 ) )
	{
		if ( PathMatch_GetDebugEnabled() )
		{
			fprintf( stderr, "Matched '%s' -> '%s'\n", path, copy );
		}
		*out = copy;
		return 2;
	}

	if ( PathMatch_GetDebugEnabled() )
	{
		fprintf( stderr, "Unmatched %s\n", path );
	}
	return 3;
}

//-----------------------------------------------------------------------------
// Per-wrap helper: resolve one path, returning the string to use.
// Sets *pHeapOut when the result is a heap copy the caller must free.
//-----------------------------------------------------------------------------
const char *ResolveOne( const char *path, bool writable, char *buf, size_t bufSize, char **pHeapOut )
{
	const char *out = NULL;
	*pHeapOut = NULL;
	int r = ResolvePath( path, &out, writable, buf, bufSize );
	if ( ( r == 1 || r == 2 ) && out )
	{
		if ( out != buf )
			*pHeapOut = (char *)out;
		return out;
	}
	return path;
}

} // namespace

//-----------------------------------------------------------------------------
// Wraps (29). Writable predicates and resolved-arg order per retail
// decompilation (see header comment). Each frees heap copies after
// forwarding.
//-----------------------------------------------------------------------------
#define TRK_WRAP __attribute__((visibility("default")))

extern "C" {

TRK_WRAP FILE *__wrap_fopen(const char *path, const char *mode)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, strpbrk( mode, "wa+" ) != NULL, buf, sizeof( buf ), &heap );
	FILE *r = __real_fopen( resolved, mode );
	free( heap );
	return r;
}

TRK_WRAP FILE *__wrap_fopen64(const char *path, const char *mode)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, strpbrk( mode, "wa+" ) != NULL, buf, sizeof( buf ), &heap );
	FILE *r = __real_fopen64( resolved, mode );
	free( heap );
	return r;
}

TRK_WRAP FILE *__wrap_freopen(const char *path, const char *mode, FILE *stream)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, strpbrk( mode, "wa+" ) != NULL, buf, sizeof( buf ), &heap );
	FILE *r = __real_freopen( resolved, mode, stream );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_open(const char *path, int flags, ...)
{
	va_list ap;
	va_start( ap, flags );
	int mode = 0;
	if ( flags & ( O_CREAT | O_TMPFILE ) )
		mode = va_arg( ap, int );
	va_end( ap );
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, ( flags & 3 ) != 0, buf, sizeof( buf ), &heap );
	int r = __real_open( resolved, flags, mode );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_open64(const char *path, int flags, ...)
{
	va_list ap;
	va_start( ap, flags );
	int mode = 0;
	if ( flags & ( O_CREAT | O_TMPFILE ) )
		mode = va_arg( ap, int );
	va_end( ap );
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, ( flags & 3 ) != 0, buf, sizeof( buf ), &heap );
	int r = __real_open64( resolved, flags, mode );
	free( heap );
	return r;
}

TRK_WRAP int __wrap___xstat(int ver, const char *path, struct stat *buf)
{
	char stackbuf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, stackbuf, sizeof( stackbuf ), &heap );
	int r = __real___xstat( ver & 0xffffffff, resolved, buf );
	free( heap );
	return r;
}

TRK_WRAP int __wrap___xstat64(int ver, const char *path, struct stat64 *buf)
{
	char stackbuf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, stackbuf, sizeof( stackbuf ), &heap );
	int r = __real___xstat64( ver & 0xffffffff, resolved, buf );
	free( heap );
	return r;
}

TRK_WRAP int __wrap___lxstat(int ver, const char *path, struct stat *buf)
{
	char stackbuf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, stackbuf, sizeof( stackbuf ), &heap );
	int r = __real___lxstat( ver & 0xffffffff, resolved, buf );
	free( heap );
	return r;
}

TRK_WRAP int __wrap___lxstat64(int ver, const char *path, struct stat64 *buf)
{
	char stackbuf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, stackbuf, sizeof( stackbuf ), &heap );
	int r = __real___lxstat64( ver & 0xffffffff, resolved, buf );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_stat(const char *path, struct stat *buf)
{
	char stackbuf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, stackbuf, sizeof( stackbuf ), &heap );
	int r = __real___xstat( 1, resolved, buf );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_stat64(const char *path, struct stat64 *buf)
{
	char stackbuf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, stackbuf, sizeof( stackbuf ), &heap );
	int r = __real___xstat64( 1, resolved, buf );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_lstat(const char *path, struct stat *buf)
{
	char stackbuf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, stackbuf, sizeof( stackbuf ), &heap );
	int r = __real___lxstat( 1, resolved, buf );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_scandir(const char *dir, struct dirent ***namelist,
	int (*filter)(const struct dirent *),
	int (*compar)(const struct dirent **, const struct dirent **))
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( dir, false, buf, sizeof( buf ), &heap );
	int r = __real_scandir( resolved, namelist, filter, compar );
	free( heap );
	return r;
}

TRK_WRAP DIR *__wrap_opendir(const char *name)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( name, false, buf, sizeof( buf ), &heap );
	DIR *r = __real_opendir( resolved );
	free( heap );
	return r;
}

TRK_WRAP char *__wrap_realpath(const char *path, char *resolved)
{
	char buf[0x200]; char *heap = NULL;
	const char *usePath = ResolveOne( path, true, buf, sizeof( buf ), &heap );
	char *r = __real_realpath( usePath, resolved );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_mkdir(const char *path, mode_t mode)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, true, buf, sizeof( buf ), &heap );
	int r = __real_mkdir( resolved, mode );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_mkfifo(const char *path, mode_t mode)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, true, buf, sizeof( buf ), &heap );
	int r = __real_mkfifo( resolved, mode );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_mknod(const char *path, mode_t mode, dev_t dev)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, true, buf, sizeof( buf ), &heap );
	int r = __xmknod( 0, resolved, mode, &dev );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_mount(const char *source, const char *target, const char *fstype, unsigned long flags, const void *data)
{
	char buf1[0x200], buf2[0x200]; char *heap1 = NULL, *heap2 = NULL;
	// Retail resolves target first, then source.
	const char *resolvedTarget = ResolveOne( target, false, buf2, sizeof( buf2 ), &heap2 );
	const char *resolvedSource = ResolveOne( source, false, buf1, sizeof( buf1 ), &heap1 );
	int r = __real_mount( resolvedSource, resolvedTarget, fstype, flags, data );
	free( heap1 );
	free( heap2 );
	return r;
}

TRK_WRAP int __wrap_rename(const char *oldpath, const char *newpath)
{
	char buf1[0x200], buf2[0x200]; char *heap1 = NULL, *heap2 = NULL;
	// Retail resolves dst (writable) first, then src.
	const char *resolvedNew = ResolveOne( newpath, true, buf2, sizeof( buf2 ), &heap2 );
	const char *resolvedOld = ResolveOne( oldpath, false, buf1, sizeof( buf1 ), &heap1 );
	int r = __real_rename( resolvedOld, resolvedNew );
	free( heap1 );
	free( heap2 );
	return r;
}

TRK_WRAP int __wrap_link(const char *oldpath, const char *newpath)
{
	char buf1[0x200], buf2[0x200]; char *heap1 = NULL, *heap2 = NULL;
	const char *resolvedNew = ResolveOne( newpath, true, buf2, sizeof( buf2 ), &heap2 );
	const char *resolvedOld = ResolveOne( oldpath, false, buf1, sizeof( buf1 ), &heap1 );
	int r = __real_link( resolvedOld, resolvedNew );
	free( heap1 );
	free( heap2 );
	return r;
}

TRK_WRAP int __wrap_symlink(const char *target, const char *linkpath)
{
	char buf1[0x200], buf2[0x200]; char *heap1 = NULL, *heap2 = NULL;
	// Retail resolves linkpath (writable) first, then target text (faithful).
	const char *resolvedLink = ResolveOne( linkpath, true, buf2, sizeof( buf2 ), &heap2 );
	const char *resolvedTarget = ResolveOne( target, false, buf1, sizeof( buf1 ), &heap1 );
	int r = __real_symlink( resolvedTarget, resolvedLink );
	free( heap1 );
	free( heap2 );
	return r;
}

TRK_WRAP int __wrap_unlink(const char *path)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, buf, sizeof( buf ), &heap );
	int r = __real_unlink( resolved );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_rmdir(const char *path)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, buf, sizeof( buf ), &heap );
	int r = __real_rmdir( resolved );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_chmod(const char *path, mode_t mode)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, buf, sizeof( buf ), &heap );
	int r = __real_chmod( resolved, mode );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_chown(const char *path, uid_t owner, gid_t group)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, buf, sizeof( buf ), &heap );
	int r = __real_chown( resolved, owner, group );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_lchown(const char *path, uid_t owner, gid_t group)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, buf, sizeof( buf ), &heap );
	int r = __real_lchown( resolved, owner, group );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_utime(const char *path, const struct utimbuf *times)
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, buf, sizeof( buf ), &heap );
	int r = __real_utime( resolved, times );
	free( heap );
	return r;
}

TRK_WRAP int __wrap_utimes(const char *path, const struct timeval times[2])
{
	char buf[0x200]; char *heap = NULL;
	const char *resolved = ResolveOne( path, false, buf, sizeof( buf ), &heap );
	int r = __real_utimes( resolved, times );
	free( heap );
	return r;
}

} // extern "C"
