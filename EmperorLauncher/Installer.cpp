#include <windows.h>
#include <string>
#include "../EmperorHooks/Error.hpp"
#include "resource.h"
#include "Lang.hpp"
#include "IsoReader.hpp"
#include "Installer.hpp"
#include "LauncherLog.hpp"
#include <filesystem>
#include <fdi.h>
#include <fcntl.h>
#include <corecrt_io.h>
#pragma comment(lib,"cabinet.lib")


std::string getExeDir()
{
  char buf[MAX_PATH] = {};
  GetModuleFileNameA(NULL, buf, MAX_PATH);
  std::string p = buf;
  size_t slash = p.find_last_of("\\/");
  return slash == std::string::npos ? std::string(".") : p.substr(0, slash);
}

void extractPatchExe(std::string path)
{
  // Copyright note: the official Westwood/EA v1.09 patch (EM109EN.EXE) is NOT
  // bundled with this program because it is copyrighted by EA/Westwood. The user
  // must supply their own copy by placing it next to the launcher executable.
  //
  // Both the English (EM109EN.EXE) and the German (EM109DE.EXE) v1.09 patch are accepted:
  // applied to the respective CD install they produce a byte-identical Game.exe (same MD5),
  // the language only lives in the data files. So the German patch works unchanged.
  // The patch matching the chosen launcher language is preferred, the other one is used as a fallback.
  const char* const patchNames[] = {
    gLang == Lang::DE ? "EM109DE.EXE" : "EM109EN.EXE",
    gLang == Lang::DE ? "EM109EN.EXE" : "EM109DE.EXE" };

  std::string sourcePath;
  while (true)
  {
    for (const char* name : patchNames)
    {
      std::string candidate = getExeDir() + "\\" + name;
      if (std::filesystem::exists(candidate))
      {
        sourcePath = candidate;
        launcherLog::write("Install: patch file %s", candidate.c_str());
        break;
      }
    }
    if (!sourcePath.empty())
      break;

    std::wstring message = std::wstring(T(
      L"The official Westwood/EA v1.09 patch was not found.\n\n"
      L"Please place your own EM109EN.EXE (English) or EM109DE.EXE (German)\n"
      L"next to EmperorSpice.exe in this folder:\n\n    ",
      L"Der offizielle Westwood/EA-Patch 1.09 wurde nicht gefunden.\n\n"
      L"Bitte lege deine eigene EM109DE.EXE (deutsch) oder EM109EN.EXE (englisch)\n"
      L"neben EmperorSpice.exe in diesen Ordner:\n\n    ")) +
      toWide(getExeDir()) + T(
      L"\n\nThis file is copyrighted by EA/Westwood and is not distributed with Emperor Spice.\n\n"
      L"Click OK after you have copied the file, or Cancel to quit.",
      L"\n\nDie Datei ist urheberrechtlich gesch\u00fctzt (EA/Westwood) und wird nicht mitgeliefert.\n\n"
      L"Klicke auf OK, sobald du die Datei kopiert hast, oder auf Abbrechen zum Beenden.");

    if (MessageBoxW(nullptr, message.c_str(),
          T(L"Emperor Spice - v1.09 patch required", L"Emperor Spice - Patch 1.09 ben\u00f6tigt"),
          MB_OKCANCEL | MB_ICONWARNING) == IDCANCEL)
      exit(1);
  }

  std::error_code ec;
  std::filesystem::copy_file(sourcePath, path,
    std::filesystem::copy_options::overwrite_existing, ec);
  release_assert(!ec);
}

void extractPatchDll(std::string patchExePath, std::string patchDllPath)
{
  HMODULE exeModule = LoadLibraryExA(patchExePath.c_str(), NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
  release_assert(exeModule);

  HRSRC resource = FindResourceA(exeModule, MAKEINTRESOURCEA(19274), MAKEINTRESOURCEA(20530));
  release_assert(resource);

  void* resourceData = LockResource(LoadResource(exeModule, resource));
  release_assert(resourceData);

  DWORD dllSize = *((DWORD*)resourceData);
  uint8_t* dllData = ((uint8_t*)resourceData) + 4;

  FILE* f = fopen(patchDllPath.c_str(), "wb");
  release_assert(f);
  release_assert(fwrite(dllData, 1, dllSize, f) == dllSize);
  fclose(f);

  FreeResource(resourceData);
  FreeLibrary(exeModule);
}


char* __stdcall patchCallback(int type, char* msg)
{
  switch (type)
  {
    case 1:
    case 2:
    case 3:
    case 4:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
      if (msg)
        puts(msg);
      break;
    default: break;
  }

  return (char*)"";
}

void patch(const std::string& installDir)
{
  std::string patchExePath = installDir + "\\EM109EN.EXE";
  std::string patchDllPath = installDir + "\\EM109EN.DLL";

  extractPatchExe(patchExePath);
  extractPatchDll(patchExePath, patchDllPath);

  HMODULE patchDll = LoadLibraryA(patchDllPath.c_str());
  release_assert(patchDll);

  typedef int(__stdcall* PFN_RTPatchApply32)(char*, void*, int);
  PFN_RTPatchApply32 RTPatchApply32 = (PFN_RTPatchApply32)GetProcAddress(patchDll, "RTPatchApply32@12");
  release_assert(RTPatchApply32);

  std::string command = "/z /noa \"" + patchExePath + "\"";


  RegDeleteTreeA(HKEY_CURRENT_USER, "emperorlauncher_westwood_patch_temp");

  HKEY key = nullptr;
  release_assert(RegCreateKeyA(HKEY_CURRENT_USER, "emperorlauncher_westwood_patch_temp", &key) == ERROR_SUCCESS);
  release_assert(RegOverridePredefKey(HKEY_LOCAL_MACHINE, key) == ERROR_SUCCESS);
  RegCloseKey(key);

  std::string gameExePath = installDir + "\\Emperor.EXE";
  release_assert(RegSetKeyValueA(HKEY_LOCAL_MACHINE, "Software\\Westwood\\Emperor", "InstallPath", REG_SZ, gameExePath.c_str(), DWORD(gameExePath.size()) + 1) == ERROR_SUCCESS);

  // 0 = patched. Anything else (e.g. "Missing or Invalid Registry/INI entry" answered with Cancel) leaves
  // the unpatched Game.exe behind; the caller checks the Game.exe checksum afterwards.
  int patchResult = RTPatchApply32((char*)command.c_str(), patchCallback, 1);
  printf("Patch result: %d\n", patchResult);
  launcherLog::write("Install: patch result %d", patchResult);

  release_assert(RegOverridePredefKey(HKEY_LOCAL_MACHINE, nullptr) == ERROR_SUCCESS);
  release_assert(RegDeleteTreeA(HKEY_CURRENT_USER, "emperorlauncher_westwood_patch_temp") == ERROR_SUCCESS);

  FreeLibrary(patchDll);

  DeleteFileA(patchExePath.c_str());
  DeleteFileA(patchDllPath.c_str());
}


FNALLOC(fnMemAlloc) {
  return malloc(cb);
}

FNFREE(fnMemFree) {
  free(pv);
}

FNOPEN(fnFileOpen) {
  return _open(pszFile, oflag, pmode);
}

FNREAD(fnFileRead) {
  return (UINT)_read(hf, pv, cb);
}

FNWRITE(fnFileWrite) {
  return (UINT)_write(hf, pv, cb);
}

FNCLOSE(fnFileClose) {
  return _close(hf);
}

FNSEEK(fnFileSeek) {
  return _lseek(hf, dist, seektype);
}

FNFDINOTIFY(fnNotify) {
  switch (fdint) {
  case fdintCOPY_FILE: {
    std::string dest = ((const char*)pfdin->pv);
    dest += "\\";

    const char* subPath = pfdin->psz1;
    if (subPath[0] == '\\')
      subPath++;

    dest += subPath;

    printf("Extracting %s\n", dest.data());

    std::filesystem::create_directories(dest.substr(0, dest.find_last_of('\\')));
    // _O_TRUNC: when installing over an existing copy, the patched Game.exe is larger than the one in the
    // cabinet. Without it the old end stays in the file, and the patch no longer recognises Game.exe.
    SetFileAttributesA(dest.c_str(), FILE_ATTRIBUTE_NORMAL); // may be write-protected
    return fnFileOpen(dest.data(), _O_BINARY | _O_CREAT | _O_TRUNC | _O_WRONLY | _O_SEQUENTIAL, _S_IREAD | _S_IWRITE);
  }

  case fdintCLOSE_FILE_INFO: {
    fnFileClose(pfdin->hf);
    SetFileAttributesA(pfdin->psz1, pfdin->attribs);
    return TRUE;
  }

  default:
    return 0;
  }
}

void ExtractCabinetFiles(
  const char* pszCabinetName,
  const char*  pszCabinetPath,
  const char* pszDestinationDir
)
{
  ERF  erf;         //FDI error structure
  HFDI hfdi = NULL; //FDI handle
  BOOL bSuccessful = FALSE;


  hfdi = FDICreate(fnMemAlloc,  //function to allocate memory
    fnMemFree,   //function to free memory
    fnFileOpen,  //function to open a file
    fnFileRead,  //function to read data from a file
    fnFileWrite, //function to write data to a file
    fnFileClose, //function to close a file
    fnFileSeek,  //function to move the file pointer
    cpuUNKNOWN,  //only used by the 16-bit version of FDI
    &erf);       //pointer the FDI error structure

  release_assert(hfdi);


  release_assert(FDICopy(hfdi,   //FDI handle
    (char*)pszCabinetName,       //the cabinet name
    (char*)pszCabinetPath,       //the cabinet path
    0,                           //not used, set to zero
    fnNotify,                    //function for notifications
    NULL,                        //not used, set to NULL
    (char*)pszDestinationDir)); //this value is application-specific

  FDIDestroy(hfdi);
}


static const byte EmperorDat[] = {
  0x6e, 0x3a, 0x76, 0x15, 0xd7, 0xed, 0x16, 0x78, 0x36, 0x0b, 0xef, 0x80, 0x25, 0xf7, 0x5c, 0x19,
  0x50, 0x53, 0x00
};

static const byte WoldataKey[] = {
  0x31, 0x35, 0x35, 0x35, 0x37, 0x31, 0x33, 0x32, 0x37, 0x35, 0x37, 0x30, 0x39, 0x32, 0x33, 0x30,
  0x38, 0x32, 0x32, 0x31, 0x39, 0x37, 0x32, 0x31, 0x32, 0x34, 0x38, 0x37, 0x37, 0x34, 0x30, 0x34,
  0x31, 0x32, 0x32, 0x31, 0x30, 0x31, 0x38, 0x32, 0x32, 0x32, 0x32, 0x30, 0x37, 0x34, 0x31, 0x31,
  0x37, 0x32, 0x39, 0x34, 0x33, 0x30, 0x39, 0x36, 0x39, 0x31, 0x34, 0x38, 0x36, 0x36, 0x33, 0x31,
  0x30, 0x38, 0x30, 0x33, 0x32, 0x36, 0x32, 0x34, 0x33, 0x32, 0x31, 0x31, 0x30, 0x33, 0x32, 0x34,
  0x32, 0x33, 0x31, 0x38, 0x31, 0x39, 0x31, 0x34, 0x32, 0x33, 0x32, 0x33, 0x30, 0x35, 0x32, 0x32,
  0x31, 0x34, 0x33, 0x39, 0x38, 0x36, 0x38, 0x30, 0x36, 0x31, 0x33, 0x36, 0x35, 0x33, 0x31, 0x38,
  0x39, 0x33, 0x37, 0x37, 0x38, 0x39, 0x36, 0x32, 0x35, 0x34, 0x38, 0x31, 0x36, 0x32, 0x36, 0x36,
  0x74, 0x0c, 0x5b
};

static const byte KeysMap[] = {
  0x02, 0x00, 0x00, 0x00, 0x00, 0x26, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00,
  0x00, 0x02, 0x00, 0x00, 0x00, 0x25, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x27, 0x00, 0x00,
  0x00, 0x04, 0x00, 0x00, 0x00, 0x26, 0x00, 0x02, 0x00, 0x05, 0x00, 0x00, 0x00, 0x28, 0x00, 0x02,
  0x00, 0x06, 0x00, 0x00, 0x00, 0x25, 0x00, 0x02, 0x00, 0x07, 0x00, 0x00, 0x00, 0x27, 0x00, 0x02,
  0x00, 0x08, 0x00, 0x00, 0x00, 0x24, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00,
  0x00, 0x0a, 0x00, 0x00, 0x00, 0x44, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x00, 0x00, 0x58, 0x00, 0x00,
  0x00, 0x0c, 0x00, 0x00, 0x00, 0x53, 0x00, 0x00, 0x00, 0x0d, 0x00, 0x00, 0x00, 0x47, 0x00, 0x00,
  0x00, 0x0e, 0x00, 0x00, 0x00, 0x54, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x43, 0x00, 0x00,
  0x00, 0x10, 0x00, 0x00, 0x00, 0x46, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x48, 0x00, 0x00,
  0x00, 0x12, 0x00, 0x00, 0x00, 0x4e, 0x00, 0x00, 0x00, 0x13, 0x00, 0x00, 0x00, 0x4d, 0x00, 0x00,
  0x00, 0x14, 0x00, 0x00, 0x00, 0x50, 0x00, 0x00, 0x00, 0x15, 0x00, 0x00, 0x00, 0x59, 0x00, 0x00,
  0x00, 0x16, 0x00, 0x00, 0x00, 0x4c, 0x00, 0x00, 0x00, 0x17, 0x00, 0x00, 0x00, 0x4b, 0x00, 0x00,
  0x00, 0x18, 0x00, 0x00, 0x00, 0x5a, 0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00, 0x2d, 0x00, 0x00,
  0x00, 0x1a, 0x00, 0x00, 0x00, 0x2e, 0x00, 0x00, 0x00, 0x1b, 0x00, 0x00, 0x00, 0x0d, 0x00, 0x00,
  0x00, 0x1c, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x1d, 0x00, 0x00, 0x00, 0xdc, 0x00, 0x00,
  0x00, 0x1e, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00, 0x51, 0x00, 0x00,
  0x00, 0x20, 0x00, 0x00, 0x00, 0x57, 0x00, 0x00, 0x00, 0x21, 0x00, 0x00, 0x00, 0x45, 0x00, 0x00,
  0x00, 0x22, 0x00, 0x00, 0x00, 0x55, 0x00, 0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x49, 0x00, 0x00,
  0x00, 0x24, 0x00, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00, 0x25, 0x00, 0x00, 0x00, 0x4a, 0x00, 0x00,
  0x00, 0x26, 0x00, 0x00, 0x00, 0x4f, 0x00, 0x00, 0x00, 0x27, 0x00, 0x00, 0x00, 0x52, 0x00, 0x00,
  0x00, 0x28, 0x00, 0x00, 0x00, 0x52, 0x00, 0x01, 0x00, 0x29, 0x00, 0x00, 0x00, 0x31, 0x00, 0x00,
  0x00, 0x2a, 0x00, 0x00, 0x00, 0x32, 0x00, 0x00, 0x00, 0x2b, 0x00, 0x00, 0x00, 0x33, 0x00, 0x00,
  0x00, 0x2c, 0x00, 0x00, 0x00, 0x34, 0x00, 0x00, 0x00, 0x2d, 0x00, 0x00, 0x00, 0x35, 0x00, 0x00,
  0x00, 0x2e, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x2f, 0x00, 0x00, 0x00, 0x37, 0x00, 0x00,
  0x00, 0x30, 0x00, 0x00, 0x00, 0x38, 0x00, 0x00, 0x00, 0x31, 0x00, 0x00, 0x00, 0x39, 0x00, 0x00,
  0x00, 0x32, 0x00, 0x00, 0x00, 0x31, 0x00, 0x02, 0x00, 0x33, 0x00, 0x00, 0x00, 0x32, 0x00, 0x02,
  0x00, 0x34, 0x00, 0x00, 0x00, 0x33, 0x00, 0x02, 0x00, 0x35, 0x00, 0x00, 0x00, 0x34, 0x00, 0x02,
  0x00, 0x36, 0x00, 0x00, 0x00, 0x35, 0x00, 0x02, 0x00, 0x37, 0x00, 0x00, 0x00, 0x36, 0x00, 0x02,
  0x00, 0x38, 0x00, 0x00, 0x00, 0x37, 0x00, 0x02, 0x00, 0x39, 0x00, 0x00, 0x00, 0x38, 0x00, 0x02,
  0x00, 0x3a, 0x00, 0x00, 0x00, 0x39, 0x00, 0x02, 0x00, 0x3b, 0x00, 0x00, 0x00, 0x31, 0x00, 0x04,
  0x00, 0x3c, 0x00, 0x00, 0x00, 0x32, 0x00, 0x04, 0x00, 0x3d, 0x00, 0x00, 0x00, 0x33, 0x00, 0x04,
  0x00, 0x3e, 0x00, 0x00, 0x00, 0x34, 0x00, 0x04, 0x00, 0x3f, 0x00, 0x00, 0x00, 0x35, 0x00, 0x04,
  0x00, 0x40, 0x00, 0x00, 0x00, 0x36, 0x00, 0x04, 0x00, 0x41, 0x00, 0x00, 0x00, 0x37, 0x00, 0x04,
  0x00, 0x42, 0x00, 0x00, 0x00, 0x38, 0x00, 0x04, 0x00, 0x43, 0x00, 0x00, 0x00, 0x39, 0x00, 0x04,
  0x00, 0x44, 0x00, 0x00, 0x00, 0x70, 0x00, 0x02, 0x00, 0x45, 0x00, 0x00, 0x00, 0x71, 0x00, 0x02,
  0x00, 0x46, 0x00, 0x00, 0x00, 0x72, 0x00, 0x02, 0x00, 0x47, 0x00, 0x00, 0x00, 0x73, 0x00, 0x02,
  0x00, 0x48, 0x00, 0x00, 0x00, 0x74, 0x00, 0x02, 0x00, 0x49, 0x00, 0x00, 0x00, 0x75, 0x00, 0x02,
  0x00, 0x4a, 0x00, 0x00, 0x00, 0x76, 0x00, 0x02, 0x00, 0x4b, 0x00, 0x00, 0x00, 0x77, 0x00, 0x02,
  0x00, 0x4c, 0x00, 0x00, 0x00, 0x78, 0x00, 0x02, 0x00, 0x4d, 0x00, 0x00, 0x00, 0x79, 0x00, 0x02,
  0x00, 0x4e, 0x00, 0x00, 0x00, 0x70, 0x00, 0x00, 0x00, 0x4f, 0x00, 0x00, 0x00, 0x71, 0x00, 0x00,
  0x00, 0x50, 0x00, 0x00, 0x00, 0x72, 0x00, 0x00, 0x00, 0x51, 0x00, 0x00, 0x00, 0x73, 0x00, 0x00,
  0x00, 0x52, 0x00, 0x00, 0x00, 0x74, 0x00, 0x00, 0x00, 0x53, 0x00, 0x00, 0x00, 0x75, 0x00, 0x00,
  0x00, 0x54, 0x00, 0x00, 0x00, 0x76, 0x00, 0x00, 0x00, 0x55, 0x00, 0x00, 0x00, 0x77, 0x00, 0x00,
  0x00, 0x56, 0x00, 0x00, 0x00, 0x78, 0x00, 0x00, 0x00, 0x57, 0x00, 0x00, 0x00, 0x79, 0x00, 0x00,
  0x00, 0x58, 0x00, 0x00, 0x00, 0x70, 0x00, 0x04, 0x00, 0x59, 0x00, 0x00, 0x00, 0x71, 0x00, 0x04,
  0x00, 0x5a, 0x00, 0x00, 0x00, 0x72, 0x00, 0x04, 0x00, 0x5b, 0x00, 0x00, 0x00, 0x73, 0x00, 0x04,
  0x00, 0x5c, 0x00, 0x00, 0x00, 0x74, 0x00, 0x04, 0x00, 0x5d, 0x00, 0x00, 0x00, 0x75, 0x00, 0x04,
  0x00, 0x5e, 0x00, 0x00, 0x00, 0x76, 0x00, 0x04, 0x00, 0x5f, 0x00, 0x00, 0x00, 0x77, 0x00, 0x04,
  0x00, 0x60, 0x00, 0x00, 0x00, 0x78, 0x00, 0x04, 0x00, 0x61, 0x00, 0x00, 0x00, 0x79, 0x00, 0x04,
  0x00, 0x62, 0x00, 0x00, 0x00, 0x56, 0x00, 0x00, 0x00, 0x63, 0x00, 0x00, 0x00, 0xbd, 0x00, 0x00,
  0x00, 0x64, 0x00, 0x00, 0x00, 0xbb, 0x00, 0x00, 0x00, 0x65, 0x00, 0x00, 0x00, 0x13, 0x00, 0x00,
  0x00, 0x66, 0x00, 0x00, 0x00, 0x42, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x42, 0x00, 0x00,
  0x00
};

std::string resourceCfg = R"(MODEL_DATA
data\model

AI_DATA
data\ai

AI_SCRIPTS_DATA
data\ai\scripts

UIDATA
data\ui

AUDIO
data\audio

3DDATA
data\3ddata

MAPS
data\maps

CAMPAIGN_DATA
data\campaign

MISSION_DATA
data\missions

MOVIES
data\movies

MOVIES1
disks\EMPEROR2\Movies

MOVIES2
disks\EMPEROR2\Movies

MOVIES3
disks\EMPEROR3\Movies

MOVIES4
disks\EMPEROR4\Movies

SAVED_GAMES
data\saves

PLAYER_DETAILS
data\details

STRINGS
data\strings

RECORD
data\record

LOGS
logs

SOUNDS
data\sounds

CD1
disks\EMPEROR2

CD2
disks\EMPEROR2

CD3
disks\EMPEROR3

CD4
disks\EMPEROR4
)";

// Thrown when the player cancels the installation (e.g. no CD at hand); caught in installEmperor.
struct InstallCancelled {};

std::string getDiskPath(const std::string& volumeName, const std::string& friendlyName)
{

  while (true)
  {
    printf("Searching for %s... ", volumeName.c_str());

    for (char drive = 'A'; drive <= 'Z'; drive++)
    {
      std::string path = std::string(1, drive) + ":\\";
      char volumeNameBuffer[MAX_PATH];

      if (GetVolumeInformationA(path.c_str(), volumeNameBuffer, MAX_PATH, NULL, NULL, NULL, NULL, 0))
      {
        if (volumeName == volumeNameBuffer)
        {
          printf("Found at %s\n", path.c_str());
          return path;
        }
      }
    }

    printf("Not found!\n");
    if (MessageBoxW(nullptr, (T(L"Please insert / mount ", L"Bitte lege ein bzw. binde ein: ") + toWide(friendlyName) +
                              T(L"\n\nOK = search again, Cancel = stop the installation.",
                                L"\n\nOK = erneut suchen, Abbrechen = Installation beenden.")).c_str(),
                    L"Emperor Spice", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
      throw InstallCancelled();
  }
}

void copyFile(const std::string& source, const std::string& destination)
{
  printf("Copying %s\n", destination.c_str());
  // Copying a file into an existing folder: name the target explicitly (same result as
  // std::filesystem::copy(file, folder) with MSVC, but works the same everywhere). A folder as
  // source (WOLAPI) keeps the old behaviour: its files are copied into the destination folder.
  std::filesystem::path src(source), dst(destination);
  if (std::filesystem::is_regular_file(src) && std::filesystem::is_directory(dst))
    dst /= src.filename();
  // Overwrite: a second attempt after a cancelled or failed installation finds the files already there.
  std::filesystem::copy(src, dst, std::filesystem::copy_options::overwrite_existing);
}

void copyFolderRecursive(const std::string& source, const std::string& destination)
{
  std::filesystem::create_directories(destination);

  for (const auto& entry : std::filesystem::directory_iterator(source))
  {
    std::string entryPath = entry.path().string();
    std::string entryName = entry.path().filename().string();

    if (entry.is_directory())
      copyFolderRecursive(entryPath, destination + "\\" + entryName);
    else
      copyFile(entryPath, destination + "\\" + entryName);
  }
}

// Extracts one disc image to destDir, printing progress to the console window.
static bool extractIso(const std::wstring& isoPath, const std::string& label, const std::string& destDir)
{
  iso::Image image{ std::filesystem::path(isoPath) };
  if (!image.valid() || image.volumeLabel() != label)
    return false;
  printf("Extracting %s from %ls\n", label.c_str(), isoPath.c_str());
  return image.extractAll(std::filesystem::path(destDir), [](const std::wstring& file) { printf("  %ls\n", file.c_str()); });
}

static void isoError(const std::wstring& isoPath)
{
  MessageBoxW(nullptr, (T(L"The ISO image could not be read:\n\n", L"Das ISO-Abbild konnte nicht gelesen werden:\n\n") + isoPath).c_str(),
              L"Emperor Spice", MB_OK | MB_ICONERROR);
}

static bool installEmperorSteps(const std::string& installDir, const std::map<std::string, std::wstring>& isoImages);

bool installEmperor(const std::string& installDir, const std::map<std::string, std::wstring>& isoImages)
{
  launcherLog::write("Install: start (%s)", isoImages.empty() ? "CDs" : "ISO files");
  bool ok = false;
  try
  {
    ok = installEmperorSteps(installDir, isoImages);
  }
  catch (const InstallCancelled&)
  {
    launcherLog::write("Install: cancelled");
  }
  catch (const std::exception& e)
  {
    launcherLog::write("Install: error: %s", e.what());
    MessageBoxW(nullptr, (T(L"The installation stopped with an error:\n\n", L"Die Installation wurde mit einem Fehler beendet:\n\n") +
                          toWide(e.what())).c_str(), L"Emperor Spice", MB_OK | MB_ICONERROR);
  }
  // The unpacked copy of disc 1 (about 650 MB) is only needed during the installation.
  std::error_code ec;
  std::filesystem::remove_all(installDir + "\\_iso_disc1", ec);
  // Not finished (e.g. cancelled at disc 3): remove Game.exe, so the next start offers the installation
  // again instead of starting a game with missing discs. The files already copied are simply overwritten.
  if (!ok)
    std::filesystem::remove(installDir + "\\Game.exe", ec);
  launcherLog::write("Install: %s", ok ? "files done" : "not completed");
  return ok;
}

static bool installEmperorSteps(const std::string& installDir, const std::map<std::string, std::wstring>& isoImages)
{
  std::filesystem::create_directories(installDir);

  // Base install + patch to v1.09
  {
    std::string diskPath;
    std::string isoTemp = installDir + "\\_iso_disc1";
    auto iso1 = isoImages.find("EMPEROR1");
    if (iso1 != isoImages.end())
    {
      // Disc 1 is unpacked to a temporary folder first; the normal install steps then read from there.
      if (!extractIso(iso1->second, "EMPEROR1", isoTemp))
      {
        isoError(iso1->second);
        return false;
      }
      diskPath = isoTemp;
    }
    else
      diskPath = getDiskPath("EMPEROR1", gLang == Lang::DE ? "CD 1 (Installations-CD)" : "disc 1 (Install disc)");

    copyFolderRecursive(diskPath + "\\INSTALL\\DATA", installDir + "\\DATA");
    copyFile(diskPath + "\\INSTALL\\EMPEROR.EXE", installDir);
    copyFile(diskPath + "\\INSTALL\\EMPEROR.LCF", installDir);
    copyFile(diskPath + "\\INSTALL\\NOTES.ICO", installDir);
    copyFile(diskPath + "\\INSTALL\\PATCHGET.DAT", installDir);
    copyFile(diskPath + "\\INSTALL\\PATCHW32.DLL", installDir);
    copyFile(diskPath + "\\INSTALL\\README.DOC", installDir);
    copyFile(diskPath + "\\INSTALL\\README.TXT", installDir);
    copyFile(diskPath + "\\INSTALL\\UNINST.EXE", installDir);
    copyFile(diskPath + "\\INSTALL\\UNINSTLL.EXE", installDir);
    copyFile(diskPath + "\\WOLAPI", installDir + "\\WOL");

    FILE* f = fopen((installDir + "\\Emperor.DAT").c_str(), "wb");
    release_assert(f);
    release_assert(fwrite(EmperorDat, 1, sizeof(EmperorDat), f) == sizeof(EmperorDat));
    fclose(f);

    f = fopen((installDir + "\\Woldata.KEY").c_str(), "wb");
    release_assert(f);
    release_assert(fwrite(WoldataKey, 1, sizeof(WoldataKey), f) == sizeof(WoldataKey));
    fclose(f);

    f = fopen((installDir + "\\KEYS.MAP").c_str(), "wb");
    release_assert(f);
    release_assert(fwrite(KeysMap, 1, sizeof(KeysMap), f) == sizeof(KeysMap));
    fclose(f);

    ExtractCabinetFiles("Game1.cab", (diskPath + "\\INSTALL\\").c_str(), installDir.c_str());

    patch(installDir);

    if (iso1 != isoImages.end())
    {
      std::error_code ec;
      std::filesystem::remove_all(isoTemp, ec);
    }
  }

  // Atreides data
  {
    auto iso = isoImages.find("EMPEROR2");
    if (iso != isoImages.end())
    {
      // Discs 2-4 are copied 1:1, so the image is unpacked straight into place.
      if (!extractIso(iso->second, "EMPEROR2", installDir + "\\disks\\EMPEROR2"))
      {
        isoError(iso->second);
        return false;
      }
    }
    else
    {
      std::string diskPath = getDiskPath("EMPEROR2", gLang == Lang::DE ? "CD 2 (Atreides)" : "disc 2 (Atreides)");
      copyFolderRecursive(diskPath, installDir + "\\disks\\EMPEROR2");
    }
  }

  // Harkonnen data
  {
    auto iso = isoImages.find("EMPEROR3");
    if (iso != isoImages.end())
    {
      // Discs 2-4 are copied 1:1, so the image is unpacked straight into place.
      if (!extractIso(iso->second, "EMPEROR3", installDir + "\\disks\\EMPEROR3"))
      {
        isoError(iso->second);
        return false;
      }
    }
    else
    {
      std::string diskPath = getDiskPath("EMPEROR3", gLang == Lang::DE ? "CD 3 (Harkonnen)" : "disc 3 (Harkonnen)");
      copyFolderRecursive(diskPath, installDir + "\\disks\\EMPEROR3");
    }
  }

  // Ordos data
  {
    auto iso = isoImages.find("EMPEROR4");
    if (iso != isoImages.end())
    {
      // Discs 2-4 are copied 1:1, so the image is unpacked straight into place.
      if (!extractIso(iso->second, "EMPEROR4", installDir + "\\disks\\EMPEROR4"))
      {
        isoError(iso->second);
        return false;
      }
    }
    else
    {
      std::string diskPath = getDiskPath("EMPEROR4", gLang == Lang::DE ? "CD 4 (Ordos)" : "disc 4 (Ordos)");
      copyFolderRecursive(diskPath, installDir + "\\disks\\EMPEROR4");
    }
  }

  // resource.cfg, patched to point at the disk directories we just created
  {
    FILE* f = fopen((installDir + "\\resource.cfg").c_str(), "w");
    release_assert(f);
    release_assert(fwrite(resourceCfg.data(), 1, resourceCfg.size(), f) == resourceCfg.size());
    fclose(f);
  }
  return true;
}
