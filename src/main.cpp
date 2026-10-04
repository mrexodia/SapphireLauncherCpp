#include "Utf8Ini.h"
#include "args.hpp"
#include "httplib.h"
#include "json.hpp"
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <windows.h>
#elif defined( __linux__ )
#include <limits.h>
#include <stdlib.h>
#endif// _WIN32

namespace fs = std::filesystem;

static fs::path executablePath( const char* argv0 )
{
#ifdef _WIN32
  wchar_t path[ MAX_PATH ];// NOLINT(*avoid-c-arrays)
  const auto length = GetModuleFileNameW( nullptr, path, MAX_PATH );
  if( length == 0 || length == MAX_PATH )
  {
    throw std::runtime_error( "Unable to determine executable path" );
  }
  return fs::weakly_canonical( path );
#elif defined( __linux__ )
  char path[ PATH_MAX ];// NOLINT(*avoid-c-arrays)
  if( realpath( "/proc/self/exe", path ) == nullptr )
  {
    throw std::runtime_error( "Unable to determine executable path" );
  }
  return fs::weakly_canonical( path );
#else
  return fs::weakly_canonical( fs::absolute( argv0 ) );
#endif
}

static std::string readFile( const fs::path& path )
{
  std::ifstream file( path );
  if( !file.is_open() )
  {
    throw std::runtime_error( "Error opening file " + path.string() );
  }
  std::string content( ( std::istreambuf_iterator< char >( file ) ), std::istreambuf_iterator< char >() );
  return content;
}

static bool equalsIgnoreCase( std::string_view left, std::string_view right )
{
  if( left.size() != right.size() )
  {
    return false;
  }
  for( size_t i = 0; i < left.size(); i++ )
  {
    auto lower = []( char ch ) { return ch >= 'A' && ch <= 'Z' ? static_cast< char >( ch + 'a' - 'A' ) : ch; };
    if( lower( left[ i ] ) != lower( right[ i ] ) )
    {
      return false;
    }
  }
  return true;
}

static bool getBool( const Utf8Ini& ini, const char* section, const char* key, bool defaultValue = false )
{
  const auto value = ini.GetValue( section, key );
  if( value.empty() )
  {
    return defaultValue;
  }
  if( value == "1" || equalsIgnoreCase( value, "true" ) || equalsIgnoreCase( value, "yes" ) ||
      equalsIgnoreCase( value, "on" ) )
  {
    return true;
  }
  if( value == "0" || equalsIgnoreCase( value, "false" ) || equalsIgnoreCase( value, "no" ) ||
      equalsIgnoreCase( value, "off" ) )
  {
    return false;
  }
  throw std::runtime_error( "Bad configuration: " + std::string( section ) + ":" + key +
                            " must be true/false, yes/no, on/off, or 1/0" );
}

static bool isAsciiLetterOrDigit( char ch )
{
  return ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) || ( ch >= '0' && ch <= '9' );
}

static bool isValidSessionId( std::string_view value )
{
  return !value.empty() && value.size() < 64 &&
         std::all_of( value.begin(), value.end(), []( char ch ) { return ( ch >= 'a' && ch <= 'f' ) || ( ch >= 'A' && ch <= 'F' ) || ( ch >= '0' && ch <= '9' ); } );
}

static bool isValidHost( std::string_view value )
{
  return !value.empty() && std::all_of( value.begin(), value.end(), []( char ch ) {
    return isAsciiLetterOrDigit( ch ) || ch == '.' || ch == '-' || ch == '_' || ch == ':' || ch == '[' ||
           ch == ']';
  } );
}

struct Arguments : public ArgumentParser {
  bool create = false;
  bool nostart = false;
  bool debug = false;

  Arguments( int argc, char** argv )
      : ArgumentParser( "Sapphire Launcher" )
  {
    addBool( "-create", create, "Create a new user." );
    addBool( "-nostart", nostart, "Don't start the game (Windows only)" );
    addBool( "-debug", debug, "Start under debugger" );
    parseOrExit( argc, argv );
  }
};

int main( int argc, char** argv )
try
{
  Arguments args( argc, argv );
  const auto launcherPath = executablePath( argv[ 0 ] );
  fs::current_path( launcherPath.parent_path() );
  auto iniPath = launcherPath;
  iniPath.replace_extension( ".ini" );
  const auto iniName = iniPath.filename().string();

  if( !fs::exists( iniPath ) )
  {
    std::ofstream file( iniPath );
    if( !file )
    {
      throw std::runtime_error( "Error creating file " + iniPath.string() );
    }
    file << R"([sapphire]
api = http://127.0.0.1:80
username = user
password = pass
executable = ffxiv_dx11.exe
debugger =
debug = false
nostart = false
languageIndex = 1
)";
    file.close();
    if( !file )
    {
      throw std::runtime_error( "Error writing file " + iniPath.string() );
    }
    std::cout << "Example " << iniName << " created" << std::endl;
    return EXIT_SUCCESS;
  }
  Utf8Ini ini;
  int errorLine = 0;
  if( !ini.Deserialize( readFile( iniPath ), errorLine ) )
  {
    std::cout << "Error deserializing " << iniName << " at line " << errorLine << std::endl;
    return EXIT_FAILURE;
  }
  auto api = ini.GetValue( "sapphire", "api" );
  while( !api.empty() && api.back() == '/' )
  {
    api.pop_back();
  }
  if( api.empty() )
  {
    throw std::runtime_error( "Bad " + iniName + ": api is empty" );
  }
  auto username = ini.GetValue( "sapphire", "username" );
  if( username.empty() )
  {
    throw std::runtime_error( "Bad " + iniName + ": username is empty" );
  }
  auto password = ini.GetValue( "sapphire", "password" );
  if( password.empty() )
  {
    throw std::runtime_error( "Bad " + iniName + ": password is empty" );
  }
  auto executable = ini.GetValue( "sapphire", "executable" );
  if( executable.empty() )
  {
    throw std::runtime_error( "Bad " + iniName + ": executable is empty" );
  }
  auto languageIndex = ini.GetValue( "sapphire", "languageIndex" );
  if( languageIndex.empty() )
  {
    throw std::runtime_error( "Bad " + iniName + ": languageIndex is empty" );
  }
  int parsedLanguageIndex = 0;
  const auto languageResult =
          std::from_chars( languageIndex.data(), languageIndex.data() + languageIndex.size(), parsedLanguageIndex );
  if( languageResult.ec != std::errc{} || languageResult.ptr != languageIndex.data() + languageIndex.size() )
  {
    throw std::runtime_error( "Bad " + iniName + ": languageIndex is not an integer" );
  }
  const auto configDebug = getBool( ini, "sapphire", "debug" );
  const auto configNoStart = getBool( ini, "sapphire", "nostart" );

  nlohmann::json request = {
          { "username", username },
          { "pass", password },
  };
  auto path = args.create ? "/sapphire-api/lobby/createAccount" : "/sapphire-api/lobby/login";

  httplib::Client client( api );
  std::cout << "POST " << api << path << std::endl;
  httplib::Result res = client.Post( path, request.dump(), "application/json" );
  if( !res )
  {
    throw std::runtime_error( "Error posting to " + api + path + ": " + httplib::to_string( res.error() ) );
  }
  if( res->status != 200 )
  {
    std::string message = args.create ? "Error creating user" : "Error logging in";
    message += ": HTTP " + std::to_string( res->status );
    if( !res->body.empty() )
    {
      message += "\n" + res->body;
    }
    if( !args.create )
    {
      message += "\nRun " + launcherPath.filename().string() + " -create to create the user.";
    }
    throw std::runtime_error( message );
  }
  const auto response = nlohmann::json::parse( res->body );
  auto frontierHost = response.at( "frontierHost" ).get< std::string >();
  auto lobbyHost = response.at( "lobbyHost" ).get< std::string >();
  auto lobbyPort = response.at( "lobbyPort" ).get< int >();
  auto sId = response.at( "sId" ).get< std::string >();
  if( !isValidSessionId( sId ) )
  {
    throw std::runtime_error( "Invalid session ID in API response" );
  }
  if( !isValidHost( lobbyHost ) )
  {
    throw std::runtime_error( "Invalid lobby host in API response" );
  }
  if( !isValidHost( frontierHost ) )
  {
    throw std::runtime_error( "Invalid frontier host in API response" );
  }


  std::vector< std::string > commandArgs;
  auto debugger = ini.GetValue( "sapphire", "debugger" );
  if( !debugger.empty() )
  {
    bool ctrlDown = false;
#ifdef _WIN32
    // Sleep a little bit to allow the user to hold down the control key
    Sleep( 500 );
    ctrlDown = ( GetAsyncKeyState( VK_CONTROL ) & 0x8000 ) != 0;
#endif// _WIN32

    if( args.debug || configDebug || ctrlDown )
    {
      commandArgs.emplace_back( debugger );
    }
  }
  commandArgs.emplace_back( executable );
  commandArgs.emplace_back( "DEV.TestSID=" + sId );
  commandArgs.emplace_back( "DEV.UseSqPack=1" );
  commandArgs.emplace_back( "DEV.DataPathType=1" );
  for( int i = 0; i < 8; i++ )
  {
    auto index = std::to_string( i + 1 );
    commandArgs.emplace_back( "DEV.LobbyHost0" + index + "=" + lobbyHost );
    commandArgs.emplace_back( "DEV.LobbyPort0" + index + "=" + std::to_string( lobbyPort ) );
  }
  commandArgs.emplace_back( "SYS.Region=3" );
  commandArgs.emplace_back( "language=" + languageIndex );
  commandArgs.emplace_back( "version=1.0.0.0" );
  commandArgs.emplace_back( "DEV.MaxEntitledExpansionID=1" );
  commandArgs.emplace_back( "DEV.GMServerHost=" + frontierHost );

  std::string command;
  for( size_t i = 0; i < commandArgs.size(); i++ )
  {
    if( i > 0 )
    {
      command += " ";
    }
    if( commandArgs[ i ].find( ' ' ) != std::string::npos )
    {
      command += "\"" + commandArgs[ i ] + "\"";
    }
    else
    {
      command += commandArgs[ i ];
    }
  }
  std::cout << command << std::endl;
  if( args.nostart || configNoStart )
  {
    return EXIT_SUCCESS;
  }

#ifdef _WIN32
  if( !fs::exists( executable ) )
  {
    throw std::runtime_error( "Bad " + iniName + ": executable '" + executable + "' does not exist" );
  }
  return system( command.c_str() );
#else
  return EXIT_SUCCESS;
#endif// _WIN32
} catch( const std::exception& e )
{
  std::cout << e.what() << std::endl;
  return EXIT_FAILURE;
}
