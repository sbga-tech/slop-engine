// Export named RVAs, declared fields and introductory virtual slots from a matching x64 PDB.
#include <windows.h>
#include <wrl/client.h>
#include <dia2.h>
#include <cstdio>
#include <cstdlib>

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

static void Layout( IDiaSymbol *type, BSTR owner )
{
	if ( wcschr( owner, '<' ) )
		return;
	if ( !wcscmp( owner, L"CountdownTimer" ) || !wcscmp( owner, L"IntervalTimer" ) )
	{
		ULONGLONG size;
		Check( type->get_length( &size ) );
		printf( "M\t%llu\tsizeof(%ls)\n", size, owner );
	}
	Children( type, SymTagBaseClass, [&]( IDiaSymbol *base, BSTR name ) {
		LONG offset;
		if ( base->get_offset( &offset ) == S_OK )
			printf( "M\t%ld\t%ls::%ls\n", offset, owner, name );
	} );
	Children( type, SymTagData, [&]( IDiaSymbol *field, BSTR name ) {
		DWORD location;
		LONG offset;
		if ( field->get_locationType( &location ) == S_OK && location == LocIsThisRel &&
			 field->get_offset( &offset ) == S_OK )
			printf( "M\t%ld\t%ls::%ls\n", offset, owner, name );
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
					printf( "V\t%lu\t%ls::%ls(char*)\t%lu\n", offset / 8, owner, name, args );
			}
			printf( "V\t%lu\t%ls::%ls\t%lu\n", offset / 8, owner, name, args );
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
	Children( scope.Get(), SymTagFunction, Address );
	// Full MSVC names distinguish overloads which have the same DIA function name.
	Children( scope.Get(), SymTagPublicSymbol, []( IDiaSymbol *symbol, BSTR name ) {
		if ( *name == '?' )
			Address( symbol, name );
	} );
	// Some TUs disagree on the layout of CTerrorGameRules. Use the type attached to the
	// implementation of its score setter rather than a header-only view from another module.
	Children( scope.Get(), SymTagFunction, []( IDiaSymbol *function, BSTR name ) {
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
	Children( scope.Get(), SymTagData, Address );
	Children( scope.Get(), SymTagUDT, Layout );
	return ferror( stdout ) ? 1 : 0;
}
