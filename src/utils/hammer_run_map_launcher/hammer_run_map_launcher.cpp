// Runs the commands of Hammer's Run Map in their own console, so Hammer stays usable during a compile.
// Hammer passes each command line as one argument, two letters 'a'-'p' per byte, low nibble first
// (CCommandExecuter::EncodeCommand in hammer/runcommands.cpp).
#include <conio.h>
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

static bool Decode( const char *arg, std::string &command )
{
	command.clear();
	for ( ; arg[0]; arg += 2 )
	{
		if ( arg[0] < 'a' || arg[0] > 'p' || arg[1] < 'a' || arg[1] > 'p' )
			return false;
		command += char( ( arg[0] - 'a' ) | ( arg[1] - 'a' ) << 4 );
	}
	return !command.empty();
}

static int Run( const std::string &command )
{
	// "cd" has to change this process: every later command inherits its directory.
	if ( !command.compare( 0, 4, "cd \"" ) && command.back() == '"' )
		return _chdir( command.substr( 4, command.size() - 5 ).c_str() );
	// cmd.exe strips one outer pair of quotes and keeps the ones around the program and its arguments.
	return system( ( "\"" + command + "\"" ).c_str() );
}

int main( int argc, char **argv )
{
	setvbuf( stdout, NULL, _IONBF, 0 );
	bool waitForKey = false;
	int result = 0;
	for ( int i = 1; i < argc && !result; ++i )
	{
		if ( !_stricmp( argv[i], "-WaitForKeypress" ) )
		{
			waitForKey = true;
			continue;
		}
		std::string command;
		if ( !Decode( argv[i], command ) )
		{
			printf( "Invalid command from Hammer: %s\n", argv[i] );
			result = 1;
			break;
		}
		printf( "\n** %s\n", command.c_str() );
		result = Run( command );
		// Later steps would use a stale map: do not compile further or start the game on it.
		if ( result )
			printf( "\n** Failed with code %d; the remaining steps were not run.\n", result );
	}
	if ( waitForKey || result )
	{
		printf( "\nPress any key to close.\n" );
		_getch();
	}
	return result;
}
