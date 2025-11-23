/*
Its is under the MIT license, to encourage reuse by cut-and-paste.

The original files are hosted here: https://github.com/sago007/PlatformFolders

Copyright (c) 2015-2016 Poul Sander

Permission is hereby granted, free of charge, to any person
obtaining a copy of this software and associated documentation files
(the "Software"), to deal in the Software without restriction,
including without limitation the rights to use, copy, modify, merge,
publish, distribute, sublicense, and/or sell copies of the Software,
and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS
BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "platform_folders.h"
#include <iostream>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <mutex>

#include "platform_folders.h"
#include <iostream>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>
#include <atomic>
#include <mutex>
#include <sstream>

namespace sago {

namespace internal {

// Thread-safe error logger
static std::atomic<ErrorLogger*> g_errorLogger(nullptr);
static std::mutex g_errorLoggerMutex;

/**
 * Log an error message
 * @param message The error message to log
 */
void logError(const std::string& message) {
    ErrorLogger* logger = g_errorLogger.load(std::memory_order_acquire);
    if (logger && *logger) {
        (*logger)(message);
    } else {
        // Default logger
        std::cerr << "PlatformFolders error: " << message << std::endl;
    }
}

/**
 * Throw an exception with logging
 * @param e The exception to throw
 */
[[noreturn]] void throwWithLogging(const PlatformFoldersException& e) {
    std::stringstream ss;
    ss << "[" << platformToString(e.getPlatform()) << "] " << e.getFunctionName() << ": " << e.what();
    logError(ss.str());
    throw e;
}

} // namespace internal

void setErrorLogger(ErrorLogger logger) {
    std::lock_guard<std::mutex> lock(internal::g_errorLoggerMutex);
    ErrorLogger* oldLogger = internal::g_errorLogger.load(std::memory_order_acquire);
    if (oldLogger) {
        delete oldLogger;
    }
    internal::g_errorLogger.store(new ErrorLogger(std::move(logger)), std::memory_order_release);
}

PlatformIdentifier getCurrentPlatform() {
#ifdef _WIN32
    return PlatformIdentifier::WIN32;
#elif defined(__APPLE__)
    return PlatformIdentifier::MACOS;
#else
    return PlatformIdentifier::LINUX;
#endif
}

std::string platformToString(PlatformIdentifier platform) {
    switch (platform) {
        case PlatformIdentifier::WIN32:
            return "WIN32";
        case PlatformIdentifier::LINUX:
            return "LINUX";
        case PlatformIdentifier::MACOS:
            return "MACOS";
        default:
            return "UNKNOWN";
    }
}

} // namespace sago

#ifndef _WIN32

#include <pwd.h>
#include <unistd.h>

namespace sago {
namespace internal {

/**
 * Retrives the effective user's home dir.
 * If the user is running as root we ignore the HOME environment. It works badly with sudo.
 * Writing to $HOME as root implies security concerns that a multiplatform program cannot be assumed to handle.
 * @return The home directory. HOME environment is respected for non-root users if it exists.
 */
std::string getHome() {
	std::string res;
	int uid = getuid();
	const char* homeEnv = std::getenv("HOME");
	if ( uid != 0 && homeEnv) {
		//We only acknowlegde HOME if not root.
		if (homeEnv[0] == '\0') {
			throwWithLogging(EnvVarInvalidException(PlatformIdentifier::LINUX, "getHome", "HOME", "Variable is empty string"));
		}
		if (homeEnv[0] != '/') {
			throwWithLogging(EnvVarInvalidException(PlatformIdentifier::LINUX, "getHome", "HOME", "Variable does not start with '/' (not absolute path)"));
		}
		res = homeEnv;
		return res;
	}
	struct passwd* pw = nullptr;
	struct passwd pwd;
	long bufsize = sysconf(_SC_GETPW_R_SIZE_MAX);
	if (bufsize < 1) {
		bufsize = 16384;
	}
	std::vector<char> buffer;
	buffer.resize(bufsize);
	int error_code = getpwuid_r(uid, &pwd, buffer.data(), buffer.size(), &pw);
	while (error_code == ERANGE) {
		// The buffer was too small. Try again with a larger buffer.
		bufsize *= 2;
		buffer.resize(bufsize);
		error_code = getpwuid_r(uid, &pwd, buffer.data(), buffer.size(), &pw);
	}
	if (error_code) {
		throwWithLogging(SystemCallFailedException(PlatformIdentifier::LINUX, "getHome", error_code, "Unable to get passwd struct: " + std::string(strerror(error_code))));
	}
	if (!pw) {
		throwWithLogging(SystemCallFailedException(PlatformIdentifier::LINUX, "getHome", 0, "getpwuid_r returned null pointer"));
	}
	const char* tempRes = pw->pw_dir;
	if (!tempRes) {
		throwWithLogging(PathValidationException(PlatformIdentifier::LINUX, "getHome", "", "User has no home directory"));
	}
	if (tempRes[0] == '\0') {
		throwWithLogging(PathValidationException(PlatformIdentifier::LINUX, "getHome", tempRes, "Home directory path is empty"));
	}
	res = tempRes;
	return res;
}

}  // namesapce internal
}  // namespace sago

#endif

#ifdef _WIN32
// Make sure we don't bring in all the extra junk with windows.h
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// stringapiset.h depends on this
#include <windows.h>
// For SUCCEEDED macro
#include <winerror.h>
// For WideCharToMultiByte
#include <stringapiset.h>
// For SHGetFolderPathW and various CSIDL "magic numbers"
#include <shlobj.h>

namespace sago {
namespace internal {

std::string win32_utf16_to_utf8(const wchar_t* wstr) {
	if (!wstr) {
		throwWithLogging(NullPtrAccessException(PlatformIdentifier::WIN32, "win32_utf16_to_utf8", "Input wchar_t* is null"));
	}
	std::string res;
	// If the 6th parameter is 0 then WideCharToMultiByte returns the number of bytes needed to store the result.
	int actualSize = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
	if (actualSize > 0) {
		//If the converted UTF-8 string could not be in the initial buffer. Allocate one that can hold it.
		std::vector<char> buffer(actualSize);
		actualSize = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, &buffer[0], static_cast<int>(buffer.size()), nullptr, nullptr);
		res = buffer.data();
	}
	if (actualSize == 0) {
		// WideCharToMultiByte return 0 for errors.
		DWORD errorCode = GetLastError();
		LPSTR errorMsg = nullptr;
		FormatMessageA(
			FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			nullptr,
			errorCode,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
			(LPSTR)&errorMsg,
			0,
			nullptr
		);
		std::string message = "UTF16 to UTF8 failed with error code: " + std::to_string(errorCode);
		if (errorMsg) {
			message += ": " + std::string(errorMsg);
			LocalFree(errorMsg);
		}
		throwWithLogging(SystemCallFailedException(PlatformIdentifier::WIN32, "win32_utf16_to_utf8", errorCode, message));
	}
	return res;
}

}  // namesapce internal
}  // namespace sago

class FreeCoTaskMemory {
	LPWSTR pointer = NULL;
public:
	explicit FreeCoTaskMemory(LPWSTR pointer) : pointer(pointer) {};
	~FreeCoTaskMemory() {
		CoTaskMemFree(pointer);
	}
};

static std::string GetKnownWindowsFolder(REFKNOWNFOLDERID folderId, const char* errorMsg) {
	LPWSTR wszPath = NULL;
	HRESULT hr;
	
	// First attempt with KF_FLAG_CREATE
	hr = SHGetKnownFolderPath(folderId, KF_FLAG_CREATE, NULL, &wszPath);
	
	// Handle E_ACCESSDENIED - retry without KF_FLAG_CREATE for non-service processes
	if (hr == E_ACCESSDENIED) {
		// Check if we're running as a service (simplified check)
		BOOL isService = FALSE;
		if (!IsUserAnAdmin() && !GetProcessWindowStation()) {
			isService = TRUE;
		}
		
		if (!isService) {
			// Retry without KF_FLAG_CREATE
			hr = SHGetKnownFolderPath(folderId, 0, NULL, &wszPath);
		}
	}
	
	// Handle E_INVALIDARG - try compatible KNOWNFOLDERID for older Windows versions
	if (hr == E_INVALIDARG) {
#ifdef FOLDERID_RoamingAppData
		if (folderId == FOLDERID_RoamingAppData) {
			// Fallback to CSIDL_APPDATA for Windows XP
			CHAR path[MAX_PATH];
			if (SHGetFolderPathA(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, path) == S_OK) {
				return std::string(path);
			}
		}
#endif
#ifdef FOLDERID_LocalAppData
		if (folderId == FOLDERID_LocalAppData) {
			// Fallback to CSIDL_LOCAL_APPDATA for Windows XP
			CHAR path[MAX_PATH];
			if (SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, path) == S_OK) {
				return std::string(path);
			}
		}
#endif
	}
	
	FreeCoTaskMemory scopeBoundMemory(wszPath);

	if (!SUCCEEDED(hr)) {
		LPSTR errorMsgStr = nullptr;
		FormatMessageA(
			FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			nullptr,
			hr,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
			(LPSTR)&errorMsgStr,
			0,
			nullptr
		);
		std::string message = std::string(errorMsg);
		message += ", HRESULT: 0x" + std::to_string(hr);
		if (errorMsgStr) {
			message += ": " + std::string(errorMsgStr);
			LocalFree(errorMsgStr);
		}
		throwWithLogging(SystemCallFailedException(PlatformIdentifier::WIN32, "GetKnownWindowsFolder", hr, message));
	}
	
	if (!wszPath) {
		throwWithLogging(NullPtrAccessException(PlatformIdentifier::WIN32, "GetKnownWindowsFolder", "SHGetKnownFolderPath returned null path"));
	}
	
	return sago::internal::win32_utf16_to_utf8(wszPath);
}

static std::string GetAppData() {
	return GetKnownWindowsFolder(FOLDERID_RoamingAppData, "RoamingAppData could not be found");
}

static std::string GetAppDataCommon() {
	return GetKnownWindowsFolder(FOLDERID_ProgramData, "ProgramData could not be found");
}

static std::string GetAppDataLocal() {
	return GetKnownWindowsFolder(FOLDERID_LocalAppData, "LocalAppData could not be found");
}
#elif defined(__APPLE__)
#else
#include <map>
#include <fstream>
#include <sys/types.h>
// For strlen and strtok
#include <cstring>
#include <sstream>
//Typically Linux. For easy reading the comments will just say Linux but should work with most *nixes

static void validateEnvironmentVariable(const char* envName, const char* envValue) {
	if (!envValue) {
		throwWithLogging(EnvVarInvalidException(PlatformIdentifier::LINUX, "validateEnvironmentVariable", envName, "Variable is null"));
	}
	if (envValue[0] == '\0') {
		throwWithLogging(EnvVarInvalidException(PlatformIdentifier::LINUX, "validateEnvironmentVariable", envName, "Variable is empty string"));
	}
	if (envValue[0] != '/') {
		throwWithLogging(EnvVarInvalidException(PlatformIdentifier::LINUX, "validateEnvironmentVariable", envName, "Variable does not start with '/' (not absolute path)"));
	}
}



static std::string getLinuxFolderDefault(const char* envName, const char* defaultRelativePath) {
	std::string res;
	const char* tempRes = std::getenv(envName);
	if (tempRes) {
		validateEnvironmentVariable(envName, tempRes);
		res = tempRes;
		return res;
	}
	std::string home = sago::internal::getHome();
	if (home.empty()) {
		throwWithLogging(PathValidationException(PlatformIdentifier::LINUX, "getLinuxFolderDefault", home, "Home directory is empty"));
	}
	res = home + "/" + defaultRelativePath;
	return res;
}

static void appendExtraFolders(const char* envName, const char* defaultValue, std::vector<std::string>& folders) {
	const char* envValue = std::getenv(envName);
	if (!envValue) {
		envValue = defaultValue;
	}
	sago::internal::appendExtraFoldersTokenizer(envName, envValue, folders);
}

#endif


namespace sago {

#if !defined(_WIN32) && !defined(__APPLE__)
namespace internal {
void appendExtraFoldersTokenizer(const char* envName, const char* envValue, std::vector<std::string>& folders) {
	std::stringstream ss(envValue);
	std::string value;
	while (std::getline(ss, value, ':')) {
		if (value[0] == '/') {
			folders.push_back(value);
		}
		else {
			//Unless the system is wrongly configured this should never happen... But of course some systems will be incorectly configured.
			//The XDG documentation indicates that the folder should be ignored but that the program should continue.
			std::cerr << "Skipping path \"" << value << "\" in \"" << envName << "\" because it does not start with a \"/\"\n";
		}
	}
}
}
#endif

std::string getDataHome() {
#ifdef _WIN32
	return GetAppData();
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Library/Application Support";
#else
	return getLinuxFolderDefault("XDG_DATA_HOME", ".local/share");
#endif
}

std::string getConfigHome() {
#ifdef _WIN32
	return GetAppData();
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Library/Application Support";
#else
	return getLinuxFolderDefault("XDG_CONFIG_HOME", ".config");
#endif
}

std::string getCacheDir() {
#ifdef _WIN32
	return GetAppDataLocal();
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Library/Caches";
#else
	return getLinuxFolderDefault("XDG_CACHE_HOME", ".cache");
#endif
}

std::string getStateDir() {
#ifdef _WIN32
	return GetAppDataLocal();
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Library/Application Support";
#else
	return getLinuxFolderDefault("XDG_STATE_HOME", ".local/state");
#endif
}

void appendAdditionalDataDirectories(std::vector<std::string>& homes) {
#ifdef _WIN32
	homes.push_back(GetAppDataCommon());
#elif !defined(__APPLE__)
	appendExtraFolders("XDG_DATA_DIRS", "/usr/local/share/:/usr/share/", homes);
#endif
}

void appendAdditionalConfigDirectories(std::vector<std::string>& homes) {
#ifdef _WIN32
	homes.push_back(GetAppDataCommon());
#elif !defined(__APPLE__)
	appendExtraFolders("XDG_CONFIG_DIRS", "/etc/xdg", homes);
#endif
}

#if !defined(_WIN32) && !defined(__APPLE__)
struct PlatformFolders::PlatformFoldersData {
	std::map<std::string, std::string> folders;
};

static void PlatformFoldersAddFromFile(const std::string& filename, std::map<std::string, std::string>& folders) {
	std::ifstream infile(filename.c_str());
	if (!infile.is_open()) {
		// File doesn't exist or can't be opened, this is normal
		return;
	}
	std::string line;
	int lineNumber = 0;
	while (std::getline(infile, line)) {
		lineNumber++;
		// Trim whitespace from start and end
		std::size_t start = line.find_first_not_of(" \t\r\n");
		std::size_t end = line.find_last_not_of(" \t\r\n");
		if (start == std::string::npos || end == std::string::npos) {
			// Empty line
			continue;
		}
		std::string trimmedLine = line.substr(start, end - start + 1);
		if (trimmedLine.empty() || trimmedLine.at(0) == '#') {
			// Comment or empty line
			continue;
		}
		if (trimmedLine.substr(0, 4) != "XDG_" || trimmedLine.find("_DIR") == std::string::npos) {
			internal::logError("Invalid line in " + filename + ", line " + std::to_string(lineNumber) + ": " + trimmedLine);
			continue;
		}
		try {
			std::size_t splitPos = trimmedLine.find('=');
			if (splitPos == std::string::npos) {
				internal::logError("Missing '=' in line " + std::to_string(lineNumber) + " of " + filename + ": " + trimmedLine);
				continue;
			}
			std::string key = trimmedLine.substr(0, splitPos);
			// Trim whitespace from key
			std::size_t keyEnd = key.find_last_not_of(" \t");
			if (keyEnd == std::string::npos) {
				internal::logError("Empty key in line " + std::to_string(lineNumber) + " of " + filename + ": " + trimmedLine);
				continue;
			}
			key = key.substr(0, keyEnd + 1);
			std::string valuePart = trimmedLine.substr(splitPos + 1);
			// Trim whitespace from value part
			std::size_t valueStart = valuePart.find_first_not_of(" \t");
			std::size_t valueEnd = valuePart.find_last_not_of(" \t");
			if (valueStart == std::string::npos || valueEnd == std::string::npos) {
				internal::logError("Empty value in line " + std::to_string(lineNumber) + " of " + filename + ": " + trimmedLine);
				continue;
			}
			valuePart = valuePart.substr(valueStart, valueEnd - valueStart + 1);
			// Check if value is quoted
			if (valuePart.size() < 2 || valuePart.front() != '"' || valuePart.back() != '"') {
				internal::logError("Value not properly quoted in line " + std::to_string(lineNumber) + " of " + filename + ": " + trimmedLine);
				continue;
			}
			std::string value = valuePart.substr(1, valuePart.size() - 2);
			// Check for unescaped quotes in value
			if (value.find('"') != std::string::npos) {
				internal::logError("Unescaped quote in value in line " + std::to_string(lineNumber) + " of " + filename + ": " + trimmedLine);
				continue;
			}
			folders[key] = value;
		} catch (std::exception&  e) {
			internal::logError("Failed to process line " + std::to_string(lineNumber) + " of " + filename + ": " + trimmedLine + ". Error: " + e.what());
			continue;
		}
	}
}

	while (std::getline(infile, line)) {
		if (line.length() == 0 || line.at(0) == '#' || line.substr(0, 4) != "XDG_" || line.find("_DIR") == std::string::npos) {
			continue;
		}
		try {
			std::size_t splitPos = line.find('=');
			std::string key = line.substr(0, splitPos);
			std::size_t valueStart = line.find('"', splitPos);
			std::size_t valueEnd = line.find('"', valueStart+1);
			std::string value = line.substr(valueStart+1, valueEnd - valueStart - 1);
			folders[key] = value;
		}
		catch (std::exception&  e) {
			std::cerr << "WARNING: Failed to process \"" << line << "\" from \"" << filename << "\". Error: "<< e.what() << "\n";
			continue;
		}
	}
}

static void PlatformFoldersFillData(std::map<std::string, std::string>& folders) {
	folders["XDG_DOCUMENTS_DIR"] = "$HOME/Documents";
	folders["XDG_DESKTOP_DIR"] = "$HOME/Desktop";
	folders["XDG_DOWNLOAD_DIR"] = "$HOME/Downloads";
	folders["XDG_MUSIC_DIR"] = "$HOME/Music";
	folders["XDG_PICTURES_DIR"] = "$HOME/Pictures";
	folders["XDG_PUBLICSHARE_DIR"] = "$HOME/Public";
	folders["XDG_TEMPLATES_DIR"] = "$HOME/.Templates";
	folders["XDG_VIDEOS_DIR"] = "$HOME/Videos";
	PlatformFoldersAddFromFile( getConfigHome()+"/user-dirs.dirs", folders);
	for (std::map<std::string, std::string>::iterator itr = folders.begin() ; itr != folders.end() ; ++itr ) {
		std::string& value = itr->second;
		if (value.compare(0, 5, "$HOME") == 0) {
			value = sago::internal::getHome() + value.substr(5, std::string::npos);
		}
	}
}
#endif

PlatformFolders::PlatformFolders() {
#if !defined(_WIN32) && !defined(__APPLE__)
	this->data = new PlatformFolders::PlatformFoldersData();
	try {
		PlatformFoldersFillData(data->folders);
	}
	catch (...) {
		delete this->data;
		throw;
	}
#endif
}

PlatformFolders::~PlatformFolders() {
#if !defined(_WIN32) && !defined(__APPLE__)
	delete this->data;
#endif
}

std::string PlatformFolders::getDocumentsFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Documents, "Failed to find My Documents folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Documents";
#else
	return data->folders["XDG_DOCUMENTS_DIR"];
#endif
}

std::string PlatformFolders::getDesktopFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Desktop, "Failed to find Desktop folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Desktop";
#else
	return data->folders["XDG_DESKTOP_DIR"];
#endif
}

std::string PlatformFolders::getPicturesFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Pictures, "Failed to find My Pictures folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Pictures";
#else
	return data->folders["XDG_PICTURES_DIR"];
#endif
}

std::string PlatformFolders::getPublicFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Public, "Failed to find the Public folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Public";
#else
	return data->folders["XDG_PUBLICSHARE_DIR"];
#endif
}

std::string PlatformFolders::getDownloadFolder1() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Downloads, "Failed to find My Downloads folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Downloads";
#else
	return data->folders["XDG_DOWNLOAD_DIR"];
#endif
}

std::string PlatformFolders::getMusicFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Music, "Failed to find My Music folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Music";
#else
	return data->folders["XDG_MUSIC_DIR"];
#endif
}

std::string PlatformFolders::getVideoFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Videos, "Failed to find My Video folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Movies";
#else
	return data->folders["XDG_VIDEOS_DIR"];
#endif
}

std::string PlatformFolders::getSaveGamesFolder1() const {
#ifdef _WIN32
	//A dedicated Save Games folder was not introduced until Vista. For XP and older save games are most often saved in a normal folder named "My Games".
	//Data that should not be user accessible should be placed under GetDataHome() instead
	return GetKnownWindowsFolder(FOLDERID_Documents, "Failed to find My Documents folder")+"\\My Games";
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Library/Application Support";
#else
	return getDataHome();
#endif
}

std::string getDesktopFolder() {
	return PlatformFolders().getDesktopFolder();
}

std::string getDocumentsFolder() {
	return PlatformFolders().getDocumentsFolder();
}

std::string getDownloadFolder() {
	return PlatformFolders().getDownloadFolder1();
}

std::string getDownloadFolder1() {
	return getDownloadFolder();
}

std::string getPicturesFolder() {
	return PlatformFolders().getPicturesFolder();
}

std::string getPublicFolder() {
	return PlatformFolders().getPublicFolder();
}

std::string getMusicFolder() {
	return PlatformFolders().getMusicFolder();
}

std::string getVideoFolder() {
	return PlatformFolders().getVideoFolder();
}

std::string getSaveGamesFolder1() {
	return PlatformFolders().getSaveGamesFolder1();
}

std::string getSaveGamesFolder2() {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_SavedGames, "Failed to find Saved Games folder");
#else
	return PlatformFolders().getSaveGamesFolder1();
#endif
}

}  //namespace sago
