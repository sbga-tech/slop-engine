// Export RVAs, layouts and call shapes from matching server and engine PDBs.
#include <windows.h>
#include <wrl/client.h>
#include <dia2.h>
#include <cstdio>
#include <cstdlib>
#include <string>

using Microsoft::WRL::ComPtr;

static void Check( HRESULT result )
{
	if ( FAILED( result ) )
	{
		fprintf( stderr, "DIA error %08lX\n", result );
		exit( 1 );
	}
}

template <class Func>
static void Children( IDiaSymbol *parent, enum SymTagEnum tag, Func visit )
{
	ComPtr<IDiaEnumSymbols> symbols;
	Check( parent->findChildren( tag, nullptr, nsNone, &symbols ) );
	ComPtr<IDiaSymbol> child;
	ULONG count;
	while ( symbols )
	{
		Check( symbols->Next( 1, child.ReleaseAndGetAddressOf(), &count ) );
		if ( !count )
			break;
		BSTR name = nullptr;
		if ( child->get_name( &name ) == S_OK )
		{
			visit( child.Get(), name );
			SysFreeString( name );
		}
	}
}

static void Address( IDiaSymbol *symbol, BSTR name )
{
	DWORD rva;
	if ( symbol->get_relativeVirtualAddress( &rva ) == S_OK && rva )
		printf( "R\t%lu\t%ls\n", rva, name );
}

// Result, optional 'm' (implicit receiver), then argument kinds; '.' ends the fixed arguments.
static char Kind( IDiaSymbol *type )
{
	DWORD tag, base;
	ULONGLONG size;
	BOOL reference;
	if ( !type || type->get_symTag( &tag ) != S_OK )
		return '?';
	if ( tag == SymTagPointerType )
	{
		ComPtr<IDiaSymbol> pointee;
		if ( type->get_type( &pointee ) == S_OK && pointee->get_symTag( &tag ) == S_OK && tag == SymTagPointerType )
			return 'P'; // The indirect cell contains a pointer too.
		return type->get_reference( &reference ) == S_OK && reference ? 'r' : 'p';
	}
	if ( tag == SymTagEnum )
		return 'e';
	if ( tag == SymTagUDT || tag == SymTagArrayType )
		return 's';
	if ( tag != SymTagBaseType || type->get_baseType( &base ) != S_OK )
		return '?';
	switch ( base )
	{
	case btNoType: return '.';
	case btBool: return 'b';
	case btFloat: return 'f';
	case btVoid: return 'v';
	case btChar:
	case btWChar:
	case btInt:
	case btUInt:
	case btLong:
	case btULong: return type->get_length( &size ) == S_OK && size == 8 ? 'q' : 'i';
	default: return '?';
	}
}

// Preserve pointer depth. In particular CUtlMemory<T *>::m_pMemory is a T **,
// not a pointer to a single T. DIA gives CV-qualified UDTs the same name.
static std::wstring TypeName( IDiaSymbol *type )
{
	ComPtr<IDiaSymbol> child;
	if ( Kind( type ) == 'p' || Kind( type ) == 'r' )
	{
		if ( type->get_type( &child ) != S_OK )
			return L"?";
		return L"*" + TypeName( child.Get() );
	}
	BSTR name = nullptr;
	if ( type->get_name( &name ) != S_OK )
		return std::wstring( 1, static_cast<wchar_t>( Kind( type ) ) );
	std::wstring text( name );
	SysFreeString( name );
	return text.empty() ? L"?" : text;
}

static void Signature( IDiaSymbol *function, DWORD value, const wchar_t *owner, BSTR name )
{
	ComPtr<IDiaSymbol> signature, result;
	ComPtr<IDiaEnumSymbols> args;
	if ( function->get_type( &signature ) != S_OK || signature->get_type( &result ) != S_OK ||
		 signature->findChildren( SymTagFunctionArgType, nullptr, nsNone, &args ) != S_OK )
		return;
	char types[128] = { Kind( result.Get() ) };
	std::wstring shape = TypeName( result.Get() );
	size_t n = 1;
	ComPtr<IDiaSymbol> receiver;
	if ( signature->get_objectPointerType( &receiver ) == S_OK && receiver )
		types[n++] = 'm';
	ComPtr<IDiaSymbol> param, type;
	ULONG count;
	while ( args->Next( 1, param.ReleaseAndGetAddressOf(), &count ) == S_OK && count )
	{
		if ( n == sizeof( types ) - 1 )
			return;
		param->get_type( type.ReleaseAndGetAddressOf() );
		types[n++] = Kind( type.Get() );
		shape += L"|" + TypeName( type.Get() );
	}
	if ( owner )
		printf( "VABI\t%lu\t%ls::%ls\t%s\t%ls\n", value, owner, name, types, shape.c_str() );
	else
		printf( "ABI\t%lu\t%ls\t%s\t%ls\n", value, name, types, shape.c_str() );
}

static DWORD slotSize = 8;

static void Layout( IDiaSymbol *type, BSTR owner )
{
	ULONGLONG size = 0;
	if ( type->get_length( &size ) == S_OK && size )
		printf( "SIZE\t%llu\t%ls\n", size, owner );
	// Include template bases: infected bots inherit CTerrorPlayer through NextBotPlayer<T>.
	Children( type, SymTagBaseClass, [&]( IDiaSymbol *base, BSTR name ) {
		LONG offset;
		if ( base->get_offset( &offset ) == S_OK )
		{
			printf( "B\t%ld\t%ls\t%ls\n", offset, owner, name );
			if ( !wcschr( owner, '<' ) )
				printf( "M\t%ld\t%ls::%ls\n", offset, owner, name );
		}
	} );
	if ( size )
		printf( "M\t%llu\tsizeof(%ls)\n", size, owner );
	Children( type, SymTagData, [&]( IDiaSymbol *field, BSTR name ) {
		DWORD location;
		LONG offset;
		if ( field->get_locationType( &location ) == S_OK && location == LocIsThisRel &&
			 field->get_offset( &offset ) == S_OK )
		{
			if ( !wcschr( owner, '<' ) )
				printf( "M\t%ld\t%ls::%ls\n", offset, owner, name );
			ComPtr<IDiaSymbol> fieldType;
			ULONGLONG length, stride;
			if ( field->get_type( &fieldType ) != S_OK || fieldType->get_length( &length ) != S_OK )
				return;
			printf( "FIELD\t%ld\t%ls\t%c\t%ls\n", offset, owner, Kind( fieldType.Get() ), name );
			DWORD tag;
			while ( fieldType->get_symTag( &tag ) == S_OK && tag == SymTagArrayType )
			{
				ComPtr<IDiaSymbol> element;
				if ( fieldType->get_type( &element ) != S_OK )
					return;
				fieldType = element;
			}
			if ( fieldType->get_length( &stride ) == S_OK && stride )
				printf( "MEM\t%ld\t%ls\t%ls\t%llu\t%llu\t%c\t%ls\n", offset, owner, name, length, stride,
					Kind( fieldType.Get() ), TypeName( fieldType.Get() ).c_str() );
		}
	} );
	Children( type, SymTagFunction, [&]( IDiaSymbol *method, BSTR name ) {
		BOOL inlined;
		if ( method->get_wasInlined( &inlined ) == S_OK && inlined )
			printf( "I\t1\t%ls::%ls\n", owner, name );
		DWORD offset;
		BOOL intro;
		if ( method->get_intro( &intro ) == S_OK && intro && method->get_virtualBaseOffset( &offset ) == S_OK )
		{
			ComPtr<IDiaSymbol> signature;
			DWORD args;
			Check( method->get_type( &signature ) );
			Signature( method, offset / slotSize, owner, name );
			Check( signature->get_count( &args ) );
			// Same arity, but only the named-key overload has a pointer as its second parameter.
			if ( !wcscmp( owner, L"IScriptVM" ) && !wcscmp( name, L"GetValue" ) )
			{
				ComPtr<IDiaEnumSymbols> params;
				ComPtr<IDiaSymbol> param, arg;
				Check( signature->findChildren( SymTagFunctionArgType, nullptr, nsNone, &params ) );
				DWORD tag;
				if ( params->Item( 1, &param ) == S_OK && param->get_type( &arg ) == S_OK &&
					 arg->get_symTag( &tag ) == S_OK && tag == SymTagPointerType )
					printf( "V\t%lu\t%ls::%ls(char*)\t%lu\n", offset / slotSize, owner, name, args );
			}
			printf( "V\t%lu\t%ls::%ls\t%lu\n", offset / slotSize, owner, name, args );
		}
	} );
}

int wmain( int argc, wchar_t **argv )
{
	if ( argc != 5 )
		return 2;
	HMODULE dia = LoadLibraryW( argv[1] );
	auto factory = reinterpret_cast<decltype( &DllGetClassObject )>( GetProcAddress( dia, "DllGetClassObject" ) );
	if ( !factory )
		return 1;
	ComPtr<IClassFactory> classes;
	Check( factory( __uuidof( DiaSource ), IID_PPV_ARGS( &classes ) ) );
	ComPtr<IDiaDataSource> source;
	Check( classes->CreateInstance( nullptr, IID_PPV_ARGS( &source ) ) );
	GUID guid;
	Check( CLSIDFromString( argv[3], &guid ) );
	Check( source->loadAndValidateDataFromPdb( argv[2], &guid, 0, wcstoul( argv[4], nullptr, 10 ) ) );
	ComPtr<IDiaSession> session;
	Check( source->openSession( &session ) );
	ComPtr<IDiaSymbol> scope;
	Check( session->get_globalScope( &scope ) );
	DWORD machine;
	Check( scope->get_machineType( &machine ) );
	if ( machine == IMAGE_FILE_MACHINE_I386 )
		slotSize = 4;
	printf( "WORD\t%lu\tpointer\n", slotSize );
	Children( scope.Get(), SymTagFunction, Address );
	// Full MSVC names distinguish overloads which have the same DIA function name.
	Children( scope.Get(), SymTagPublicSymbol, []( IDiaSymbol *symbol, BSTR name ) {
		if ( *name == '?' )
			Address( symbol, name );
	} );
	// Some TUs disagree on the layout of CTerrorGameRules. Use the type attached to the
	// implementation of its score setter rather than a header-only view from another module.
	Children( scope.Get(), SymTagFunction, []( IDiaSymbol *function, BSTR name ) {
		DWORD rva;
		if ( function->get_relativeVirtualAddress( &rva ) == S_OK && rva )
			Signature( function, rva, nullptr, name );
		if ( wcscmp( name, L"CTerrorGameRules::SetCampaignScores" ) )
			return;
		ComPtr<IDiaSymbol> owner;
		if ( function->get_classParent( &owner ) == S_OK )
		{
			Children( owner.Get(), SymTagData, []( IDiaSymbol *field, BSTR member ) {
				LONG offset;
				if ( field->get_offset( &offset ) == S_OK )
					printf( "M\t%ld\tCTerrorGameRules::%ls@SetCampaignScores\n", offset, member );
			} );
		}
	} );
	Children( scope.Get(), SymTagData, []( IDiaSymbol *symbol, BSTR name ) {
		Address( symbol, name );
		ComPtr<IDiaSymbol> type, pointed;
		DWORD rva;
		if ( symbol->get_relativeVirtualAddress( &rva ) != S_OK || !rva || symbol->get_type( &type ) != S_OK )
			return;
		bool indirect = Kind( type.Get() ) == 'p';
		if ( indirect && type->get_type( &pointed ) != S_OK )
			return;
		BSTR owner = nullptr;
		if ( ( indirect ? pointed : type )->get_name( &owner ) == S_OK )
		{
			printf( "OBJECT\t%lu\t%ls\t%d\t%ls\n", rva, name, indirect, owner );
			SysFreeString( owner );
		}
	} );
	Children( scope.Get(), SymTagUDT, Layout );
	return ferror( stdout ) ? 1 : 0;
}
