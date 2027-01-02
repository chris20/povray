//******************************************************************************
///
/// @file windows/pvfolder.cpp
///
/// Opening a folder, or showing one file in its folder, in the program that the
/// user has chosen for that.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2017 Persistence of Vision Raytracer Pty. Ltd.
///
/// POV-Ray is free software: you can redistribute it and/or modify
/// it under the terms of the GNU Affero General Public License as
/// published by the Free Software Foundation, either version 3 of the
/// License, or (at your option) any later version.
///
/// POV-Ray is distributed in the hope that it will be useful,
/// but WITHOUT ANY WARRANTY; without even the implied warranty of
/// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
/// GNU Affero General Public License for more details.
///
/// You should have received a copy of the GNU Affero General Public License
/// along with this program.  If not, see <http://www.gnu.org/licenses/>.
///
/// ----------------------------------------------------------------------------
///
/// POV-Ray is based on the popular DKB raytracer version 2.12.
/// DKBTrace was originally written by David K. Buck.
/// DKBTrace Ver 2.0-2.12 were written by David K. Buck & Aaron A. Collins.
///
/// @endparblock
///
//******************************************************************************

#include "pvfolder.h"
#include "pvfilename.h"

#include <objbase.h>
#include <process.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>
#include <memory>

namespace povwin
{

namespace
{

struct Errand
{
  HWND                  Owner ;
  std::wstring          Folder ;
  std::wstring          File ;                  // empty: only the folder is wanted
} ;

std::wstring WithBackslashes (std::wstring Name)
{
  std::replace (Name.begin (), Name.end (), L'/', L'\\') ;
  return (Name) ;
}

bool AskToOpen (HWND Owner, const wchar_t *Action, const wchar_t *Folder)
{
  SHELLEXECUTEINFOW     info = { sizeof (info) } ;

  info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI ;         // the thread has no message loop, and it ends soon
  info.hwnd = Owner ;
  info.lpVerb = Action ;
  info.lpFile = Folder ;
  info.nShow = SW_SHOWNORMAL ;
  return (ShellExecuteExW (&info) != FALSE) ;
}

bool AskToSelect (const wchar_t *File)
{
  PIDLIST_ABSOLUTE      item = NULL ;

  if (FAILED (SHParseDisplayName (File, NULL, &item, 0, NULL)))
    return (false) ;
  // an item given without any children is itself the one to be selected, in the folder that holds it
  HRESULT               result = SHOpenFolderAndSelectItems (item, 0, NULL, 0) ;
  CoTaskMemFree (item) ;
  return (SUCCEEDED (result)) ;
}

void TellUser (HWND Owner, const wchar_t *Folder)
{
  std::wstring          text = std::wstring (L"The folder \"") + Folder + L"\" could not be opened.\n\nPerhaps it has been moved or deleted, or its drive is not available." ;

  MessageBoxW (Owner, text.c_str (), L"POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION) ;
}

unsigned __stdcall RunErrand (void *Data)
{
  std::unique_ptr<Errand> job (static_cast<Errand *> (Data)) ;
  HRESULT               com = CoInitializeEx (NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE) ;

  if (job->File.empty () || !TheFolderShell.Select (job->File.c_str ()))
    if (!TheFolderShell.Open (job->Owner, NULL, job->Folder.c_str ()))
      TheFolderShell.Tell (job->Owner, job->Folder.c_str ()) ;
  if (SUCCEEDED (com))
    CoUninitialize () ;
  return (0) ;
}

void Send (HWND Owner, const std::wstring& Folder, const std::wstring& File, DWORD Wait)
{
  Errand                *job = new Errand { Owner, Folder, File } ;
  HANDLE                thread = reinterpret_cast<HANDLE> (_beginthreadex (NULL, 0, RunErrand, job, 0, NULL)) ;

  if (thread == NULL)
  {
    RunErrand (job) ;                           // no thread to be had: then the caller has to wait
    return ;
  }
  WaitForSingleObject (thread, Wait) ;
  CloseHandle (thread) ;
}

}

FolderShell             TheFolderShell = { AskToOpen, AskToSelect, TellUser } ;

void OpenFolder (HWND Owner, const char *Folder, DWORD Wait)
{
  std::wstring          name = FolderForShell (WideText (Folder)) ;

  if (!name.empty ())
    Send (Owner, name, std::wstring (), Wait) ;
}

void ShowFileInFolder (HWND Owner, const char *File, DWORD Wait)
{
  std::wstring          name = WithBackslashes (WideText (File)) ;
  std::wstring          folder = FolderOfFile (name) ;

  if (!folder.empty ())
    Send (Owner, folder, name, Wait) ;
}

std::string ChooseFolder (HWND Owner, const wchar_t *Title, const std::string& Start)
{
  const HRESULT         com = CoInitializeEx (NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE) ;
  std::string           chosen ;
  IFileOpenDialog       *dialog = NULL ;
  IShellItem            *item = NULL ;
  FILEOPENDIALOGOPTIONS options = 0 ;
  wchar_t               *name = NULL ;

  if (SUCCEEDED (CoCreateInstance (__uuidof (FileOpenDialog), NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (&dialog))))
  {
    dialog->GetOptions (&options) ;
    dialog->SetOptions (options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR) ;
    dialog->SetTitle (Title) ;
    if (SUCCEEDED (SHCreateItemFromParsingName (WithBackslashes (WideText (Start.c_str ())).c_str (), NULL, IID_PPV_ARGS (&item))))
    {
      dialog->SetFolder (item) ;
      item->Release () ;
    }
    if (SUCCEEDED (dialog->Show (Owner)) && SUCCEEDED (dialog->GetResult (&item)))
    {
      if (SUCCEEDED (item->GetDisplayName (SIGDN_FILESYSPATH, &name)))
      {
        if (!NameInCodePage (FolderForShell (name), chosen))
        {
          chosen.clear () ;
          SayNotUsable (Owner, std::vector<std::wstring> (1, name)) ;
        }
        CoTaskMemFree (name) ;
      }
      item->Release () ;
    }
    dialog->Release () ;
  }
  if (SUCCEEDED (com))
    CoUninitialize () ;
  return (chosen) ;
}

std::wstring FolderForShell (const std::wstring& Folder)
{
  std::wstring          name = WithBackslashes (Folder) ;

  if (!name.empty () && name [name.size () - 1] != L'\\')
    name += L'\\' ;
  return (name) ;
}

std::wstring FolderOfFile (const std::wstring& File)
{
  std::wstring          name = WithBackslashes (File) ;
  size_t                last = name.rfind (L'\\') ;

  return (last == std::wstring::npos ? std::wstring () : name.substr (0, last + 1)) ;
}

std::vector<std::string> ChooseFiles (HWND Owner, const wchar_t *Title, const std::string& Folder)
{
  // the types of the Open dialog
  static const COMDLG_FILTERSPEC types [] =
  {
    { L"POV-Ray Files (*.pov;*.inc;*.ini;*.mac;*.mcr)", L"*.pov;*.inc;*.ini;*.mac;*.mcr" },
    { L"POV-Ray Source (*.pov)", L"*.pov" },
    { L"Include Files (*.inc;*.mac;*.mcr)", L"*.inc;*.mac;*.mcr" },
    { L"INI files (*.ini)", L"*.ini" },
    { L"Text Files (*.txt)", L"*.txt" },
    { L"All Files (*.*)", L"*.*" }
  } ;
  const HRESULT             com = CoInitializeEx (NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE) ;
  std::vector<std::string>  chosen ;
  std::vector<std::wstring> not_usable ;
  IFileOpenDialog           *dialog = NULL ;
  IShellItem                *item = NULL ;
  IShellItemArray           *items = NULL ;
  FILEOPENDIALOGOPTIONS     options = 0 ;
  DWORD                     count = 0 ;

  if (SUCCEEDED (CoCreateInstance (__uuidof (FileOpenDialog), NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (&dialog))))
  {
    dialog->GetOptions (&options) ;
    dialog->SetOptions (options | FOS_ALLOWMULTISELECT | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_NOCHANGEDIR) ;
    dialog->SetTitle (Title) ;
    dialog->SetFileTypes (sizeof (types) / sizeof (types [0]), types) ;
    if (SUCCEEDED (SHCreateItemFromParsingName (WithBackslashes (WideText (Folder.c_str ())).c_str (), NULL, IID_PPV_ARGS (&item))))
    {
      dialog->SetFolder (item) ;
      item->Release () ;
    }
    if (SUCCEEDED (dialog->Show (Owner)) && SUCCEEDED (dialog->GetResults (&items)))
    {
      items->GetCount (&count) ;
      for (DWORD i = 0 ; i < count ; i++)
      {
        wchar_t     *name = NULL ;
        std::string usable ;
        if (FAILED (items->GetItemAt (i, &item)))
          continue ;
        if (SUCCEEDED (item->GetDisplayName (SIGDN_FILESYSPATH, &name)))
        {
          if (NameInCodePage (name, usable))
            chosen.push_back (usable) ;
          else
            not_usable.push_back (name) ;
          CoTaskMemFree (name) ;
        }
        item->Release () ;
      }
      items->Release () ;
    }
    dialog->Release () ;
  }
  if (SUCCEEDED (com))
    CoUninitialize () ;
  SayNotUsable (Owner, not_usable) ;
  return (chosen) ;
}

}
