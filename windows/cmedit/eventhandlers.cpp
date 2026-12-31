//******************************************************************************
///
/// @file windows/cmedit/eventhandlers.cpp
///
/// This file is part of the editor's code.
///
/// @author Christopher J. Cason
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

#include "cmedit.h"
#include "cscintilla.h"
#include "settings.h"
#include "menusupport.h"
#include "eventhandlers.h"
#include "editorinterface.h"
#include "dialogs.h"
#include "..\pvcommands.h"
#include "..\pvedit.h"
#include "..\pvfolder.h"
#include "..\pvprefsdata.h"
#include "keymap.h"
#include "editcmds.h"

using namespace povwin;

HGLOBAL                 hPrinterDevMode ;
HGLOBAL                 hPrinterDevName ;

extern int              AutoReload ;
extern int              EditorCount ;
extern int              NotifyBase ;
extern int              PrintPointSize ;
extern int              PrintUseBorder ;
extern int              PrintTopMargin ;
extern int              PrintLeftMargin ;
extern int              PrintBottomMargin ;
extern int              PrintRightMargin ;
extern bool             CreateBackups ;
extern bool             LastOverwrite ;
extern bool             UndoAfterSave ;
extern bool             PrintUseColor ;
extern bool             PrintUseFancyText ;
extern bool             PrintUsePageNumbers ;
extern bool             PrintUseDateTime ;
extern bool             PrintUseFileName ;
extern bool             PrintMarginUnitsMetric ;
extern char             MessageWinTitle[];
extern HWND             hMainWindow ;
extern HWND             hStatusWindow ;
extern HWND             hTabWindow ;
extern HWND             hNotifyWindow ;
extern CCodeMax         *Editors [MAX_EDITORS] ;
extern CCodeMax         *Editor ;
extern CodemaxColors    CJCColours ;
extern CodemaxColors    DefaultColours ;
extern HINSTANCE        hInstance ;
extern const char       *WindowList[MAX_EDITORS + 1];
extern CStdString       InsertPath ;
extern CStdString       IncludeFilename ;
extern CStdString       CommandLine ;
extern CStdString       POVRayIniPath ;
extern CStdString       DocumentsPath ;
extern CStdStringList   RecentFiles ;
extern CStdStringList   OlderFiles ;
extern CStdStringList   InsertMenuItems ;
extern EditConfigStruct EditConfig ;

void LocateRecentFile (CStdString FileName, CCodeMax *e)
{
  int                   count ;
  CStdString            str ;

  count = RecentFiles.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
  {
    str = RecentFiles [i] ;
    if (FileName.CompareNoCase(DecodeFilename(GetNextField(str))) == 0)
    {
      e->SetLineNo (atoi (GetNextField (str))) ;
      e->SetColNo (atoi (GetNextField (str))) ;
      e->SetTopLine (atoi (GetNextField (str))) ;
      e->SetLanguage ((TLanguage) atoi (GetNextField (str))) ;
      e->SetTabSize (atoi (GetNextField (str))) ;
      e->SetAutoIndent ((TAutoIndent) atoi (GetNextField (str))) ;
      return ;
    }
  }
  count = OlderFiles.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
  {
    str = OlderFiles [i] ;
    if (FileName.CompareNoCase(DecodeFilename(GetNextField(str))) == 0)
    {
      e->SetLineNo (atoi (GetNextField (str))) ;
      e->SetColNo (atoi (GetNextField (str))) ;
      e->SetTopLine (atoi (GetNextField (str))) ;
      e->SetLanguage ((TLanguage) atoi (GetNextField (str))) ;
      e->SetTabSize (atoi (GetNextField (str))) ;
      e->SetAutoIndent ((TAutoIndent) atoi (GetNextField (str))) ;
    }
  }
}

void ConstrainCaretClick (WPARAM wParam, LPARAM lParam)
{
  EditConfig.SelBoundsEnabled = !EditConfig.SelBoundsEnabled ;
  if (EditConfig.SelBoundsEnabled)
    CursorBeyondEOL = false ;
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->EnableSelBounds (EditConfig.SelBoundsEnabled) ;
}

void FindClick ()
{
  CCodeMax              *e = Editor ;

  e->Find () ;
  EditConfig.WholeWordEnabled = e->IsWholeWordEnabled () ;
  EditConfig.CaseSensitive = e->IsCaseSensitiveEnabled () ;
  EditConfig.RegexpEnabled = e->IsRegExpEnabled () ;
}

void ReplaceClick ()
{
  CCodeMax              *e = Editor ;

  e->Replace () ;
  EditConfig.WholeWordEnabled = e->IsWholeWordEnabled () ;
  EditConfig.CaseSensitive = e->IsCaseSensitiveEnabled () ;
  EditConfig.RegexpEnabled = e->IsRegExpEnabled () ;
}

// saves the text of e under another name, which its tab has from then on
void SaveFileAs (CCodeMax *e, const EditTagStruct &tag)
{
  char                  oldName [_MAX_PATH] ;
  TCITEM                item ;
  bool                  other = false ;             // under another name the text has no backup yet
  std::string           why ;
  bool                  &kept = _stricmp (tag.LongName, e->m_Tag.LongName) == 0 ? e->m_BackedUp : other ;

  strcpy (oldName, e->m_Tag.LongName) ;
  if (!e->WriteTo (tag, kept, &why))
  {
    MessageBox (hMainWindow, NotSavedText (tag.ShortName, why).c_str (), "POV-Ray Editor", MB_OK | MB_ICONEXCLAMATION) ;
    return ;
  }
  e->m_BackedUp = kept ;
  e->m_Tag = tag ;
  e->UnderlayFileNamed () ;
  e->UpdateFileTime () ;
  // a built-in file that has been saved is an ordinary one from now on
  if (IsBuiltinName (oldName))
    e->SetReadOnly (false) ;
  if (strcmp (tag.LongName, oldName) != 0)
  {
    item.mask = TCIF_TEXT ;
    item.dwState = item.dwStateMask = 0 ;
    item.pszText = (LPSTR) tag.ShortName ;
    TabCtrl_SetItem (hTabWindow, e->m_Index + 1, &item) ;
    UpdateRecent () ;
    e->SetLanguageBasedOnFileType () ;
    AddToRecent (EncodeFilename(tag.LongName)) ;
  }
  // pretend the tab has changed so the window caption is updated
  SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + NotifyTabChange, GetFlags ()) ;
}

void SaveAsClick (WPARAM wParam, LPARAM lParam)
{
  CCodeMax              *e = Editor ;               // another file can come to the front while the dialog is open
  EditTagStruct         tag = e->m_Tag ;

  if (e->AskFileName (&tag))
    SaveFileAs (e, tag) ;
}

int MetricToInchThousandths (int Hundredths)
{
  return (MulDiv (Hundredths, 1000, 2540)) ;
}

// The number of pages that were printed, or -1 and the reason in GetLastError (), or PrintNoRoom. Output is a file to print into, NULL
// for the printer itself; with "FILE:" Windows asks for its name.
const int         PrintNoRoom = -2 ;                // for the text, between these margins on this paper

int PrintText (CCodeMax *e, const CodemaxPrintEx &What, const char *Output)
{
  const int       x = GetDeviceCaps (What.DC, PHYSICALOFFSETX) ;
  const int       y = GetDeviceCaps (What.DC, PHYSICALOFFSETY) ;
  PrintPaper      paper = { GetDeviceCaps (What.DC, LOGPIXELSX), GetDeviceCaps (What.DC, LOGPIXELSY),
                            { -x, -y, GetDeviceCaps (What.DC, PHYSICALWIDTH) - x, GetDeviceCaps (What.DC, PHYSICALHEIGHT) - y },
                            { 0, 0, GetDeviceCaps (What.DC, HORZRES), GetDeviceCaps (What.DC, VERTRES) } } ;
  const HWND      window = e->m_hWnd ;
  DOCINFO         di ;
  int             pages = 0 ;

  memset (&di, 0, sizeof (di)) ;
  di.cbSize = sizeof (di) ;
  di.lpszDocName = e->m_Tag.ShortName ;
  di.lpszOutput = Output ;
  if (!e->HasRoomToPrint (What, paper))
    return (PrintNoRoom) ;
  if (StartDoc (What.DC, &di) <= 0)
    return (-1) ;
  // (Windows may have asked for the name of a file, and the text can have been closed while it did)
  if (IsWindow (window))
    pages = e->PrintPages (What, paper, StartPage, EndPage) ;
  if (pages <= 0)
  {
    const DWORD error = GetLastError () ;
    AbortDoc (What.DC) ;
    SetLastError (error) ;
  }
  else if (EndDoc (What.DC) <= 0)
    pages = -1 ;
  return (pages) ;
}

// The margins that a page gets: those of File > Page Setup in the unit that it had, or 0.75 inch if it was never used, in the
// unit that Metric asks for.
RECT MarginsOfPage (bool &Metric)
{
  RECT r ;

  if (PrintLeftMargin < 0 || PrintTopMargin < 0 || PrintRightMargin < 0 || PrintBottomMargin < 0)
  {
    const int usual = Metric ? 1905 : 750 ;

    SetRect (&r, usual, usual, usual, usual) ;
  }
  else
  {
    Metric = PrintMarginUnitsMetric ;
    SetRect (&r, PrintLeftMargin, PrintTopMargin, PrintRightMargin, PrintBottomMargin) ;
  }
  return (r) ;
}

void PrintClick (void)
{
  CodemaxRange    range ;
  PRINTDLG        pd ;
  CodemaxPrintEx  cmpex ;
  CCodeMax        *e = Editor ;
  const CStdString name = e->m_Tag.ShortName ;

  memset (&range, 0, sizeof (CodemaxRange)) ;
  e->GetSel (&range) ;

  ZeroMemory (&pd, sizeof (pd)) ;
  pd.lStructSize = sizeof (pd) ;
  pd.hwndOwner = hMainWindow ;
  pd.hDevMode = hPrinterDevMode ;
  pd.hDevNames = hPrinterDevName ;
  pd.nMinPage = 1 ;
  pd.nMaxPage = 9999 ;
  pd.lpfnPrintHook = PrintHook ;
  pd.lpPrintTemplateName = MAKEINTRESOURCE (IDD_PRINT) ;
  pd.Flags = PD_RETURNDC | PD_USEDEVMODECOPIESANDCOLLATE | PD_ENABLEPRINTHOOK | PD_ENABLEPRINTTEMPLATE ;
  if (memcmp (&range.End, &range.Start, sizeof (CodemaxPos)) == 0)
    pd.Flags |= PD_NOSELECTION ;
  else
    pd.Flags |= PD_SELECTION ;
  pd.hInstance = hInstance ;

  if (PrintDlg (&pd))
  {
    hPrinterDevMode = pd.hDevMode ;
    hPrinterDevName = pd.hDevNames ;

    ZeroMemory (&cmpex, sizeof (cmpex)) ;

    cmpex.DC = pd.hDC ;

    if (PrintUseColor)
      cmpex.Flags |= CODEMAX_PRINT_COLOR ;
    if (PrintUseFancyText)
      cmpex.Flags |= CODEMAX_PRINT_RICHFONTS ;
    if (PrintUseBorder)
      cmpex.Flags |= CODEMAX_PRINT_BORDERTHIN << (PrintUseBorder - 1) ;
    if (PrintUseDateTime)
      cmpex.Flags |= CODEMAX_PRINT_DATETIME ;
    if (PrintUsePageNumbers)
      cmpex.Flags |= CODEMAX_PRINT_PAGENUMS ;

    if (PrintUseFileName)
    {
      cmpex.Flags |= CODEMAX_PRINT_FILENAME ;
      cmpex.FileName = name ;
    }

    if ((pd.Flags & PD_SELECTION) != 0)
      cmpex.Flags |= CODEMAX_PRINT_SELECTION ;

    if (PrintPointSize != 0)
      cmpex.PointSize = PrintPointSize ;

    if ((pd.Flags & PD_PAGENUMS) != 0)
    {
      cmpex.Flags |= CODEMAX_PRINT_PAGERANGE ;
      cmpex.FirstPage = pd.nFromPage ;
      cmpex.LastPage = pd.nToPage ;
    }

    bool metric = false ;
    cmpex.Margin = MarginsOfPage (metric) ;
    if (metric)
      SetRect (&cmpex.Margin, MetricToInchThousandths (cmpex.Margin.left), MetricToInchThousandths (cmpex.Margin.top),
               MetricToInchThousandths (cmpex.Margin.right), MetricToInchThousandths (cmpex.Margin.bottom)) ;

    const int     pages = PrintText (e, cmpex, (pd.Flags & PD_PRINTTOFILE) != 0 ? "FILE:" : NULL) ;
    const DWORD   error = GetLastError () ;
    DeleteDC (pd.hDC) ;
    if (pages == 0)
      ShowMessage ("Nothing was printed: there is no text on these pages.", MB_ICONINFORMATION) ;
    else if (pages == PrintNoRoom)
      ShowMessage ("Nothing was printed: the margins leave no room for the text on this paper.\n\nYou can change them under File > Page Setup.",
                   MB_ICONINFORMATION) ;
    else if (pages < 0 && error != ERROR_CANCELLED && error != ERROR_PRINT_CANCELLED)     // (no name given for the file)
      ShowErrorMessage (name, "This file could not be printed", error) ;
  }
}

void PageSetupClick (HWND Owner)
{
  PAGESETUPDLG          psd ;
  char                  system [4] = "" ;

  // the window begins with the margins that count now. New ones are given in the unit of this user: "1" is that of the USA
  GetLocaleInfo (LOCALE_USER_DEFAULT, LOCALE_IMEASURE, system, sizeof (system)) ;
  bool metric = system [0] != '1' ;

  ZeroMemory (&psd, sizeof (psd)) ;
  psd.lStructSize = sizeof (psd) ;
  psd.hwndOwner = Owner != NULL ? Owner : hMainWindow ;
  psd.hDevMode = hPrinterDevMode ;
  psd.hDevNames = hPrinterDevName ;
  psd.rtMargin = MarginsOfPage (metric) ;
  psd.Flags = PSD_ENABLEPAGESETUPHOOK | PSD_ENABLEPAGESETUPTEMPLATE | PSD_MARGINS |
              (metric ? PSD_INHUNDREDTHSOFMILLIMETERS : PSD_INTHOUSANDTHSOFINCHES) ;
  psd.hInstance = hInstance ;
  psd.lpfnPageSetupHook = PageSetupHook ;
  psd.lpPageSetupTemplateName = MAKEINTRESOURCE (IDD_PAGESETUP) ;

  if (PageSetupDlg (&psd))
  {
    hPrinterDevMode = psd.hDevMode ;
    hPrinterDevName = psd.hDevNames ;
    PrintLeftMargin = psd.rtMargin.left ;
    PrintTopMargin = psd.rtMargin.top ;
    PrintRightMargin = psd.rtMargin.right ;
    PrintBottomMargin = psd.rtMargin.bottom ;
    PrintMarginUnitsMetric = (psd.Flags & PSD_INHUNDREDTHSOFMILLIMETERS) != 0 ;
  }
}

void ScrollBarsClick (WPARAM wParam, LPARAM lParam)
{
  int                   i ;
  CCodeMax              **e ;

  EditConfig.ScrollBars = (TScrollStyle) (LOWORD (wParam) - CM_SCROLLFIRST) ;
  for (i = 0, e = Editors ; i < EditorCount ; i++, e++)
  {
    (*e)->SetScrollBars (EditConfig.ScrollBars) ;
    (*e)->EnableVSplitter (true) ;
    (*e)->EnableHSplitter (true) ;
  }
}

void SetTabSizeClick (WPARAM wParam, LPARAM lParam)
{
  CCodeMax              *e = Editor ;

  if (e != NULL)
  {
    int result = ShowEnterValueDialog ("Enter New Tab Size", 1, 16, e->GetTabSize ()) ;
    if (result >= 1 && result <= 16)
      e->SetTabSize (result) ;
  }
}

static bool IsAbsolutePath (const CStdString &Name)
{
  return (Name [0] == '\\' || Name [0] == '/' || (Name.length () > 1 && isalpha ((unsigned char) Name [0]) && Name [1] == ':')) ;
}

static LibraryFoldersFunction LibraryFoldersOf ;

extern "C" void SetLibraryFolders (LibraryFoldersFunction Folders)
{
  LibraryFoldersOf = Folders ;
}

// The file that a name in an #include leads to: in the folder of the file it is in (Current), in the folders that the settings
// folder's povray.ini names and in those of a povray.ini beside the file, in the documents' include folder, or built into the
// program. "" if there is none. (A render can have more folders: from the options beside the toolbar's list of sizes, and from
// an INI file that is rendered.) The standard files that a built-in file includes are the built-in ones.
CStdString FindIncludeFile (LPCSTR Name, LPCSTR Current)
{
  CStdString            folder ;                    // of the file it is in; a new or a built-in file has none
  CStdString            str ;
  std::vector<std::string> libraries ;
  std::string           builtin = BuiltinName (Name) ;

  if (IsBuiltinName (Name) || IsAbsolutePath (Name))
    return (FileExists (Name) ? Name : "") ;
  if (IsBuiltinName (Current))
  {
    if (IsBuiltinInclude (builtin.c_str ()))
      return (builtin.c_str ()) ;
  }
  else
    folder = GetFilePath (Current) ;
  if (folder != "" && FileExists (folder + "\\" + Name))
    return (folder + "\\" + Name) ;

  if (LibraryFoldersOf != NULL)
  {
    libraries = LibraryFoldersOf ((LPCSTR) POVRayIniPath) ;
    if (folder != "")
    {
      const std::vector<std::string> beside = LibraryFoldersOf ((LPCSTR) (folder + "\\povray.ini")) ;
      libraries.insert (libraries.end (), beside.begin (), beside.end ()) ;
    }
    const std::vector<std::string> own = LibraryFoldersOf ("") ;
    libraries.insert (libraries.end (), own.begin (), own.end ()) ;
  }
  for (const std::string &library : libraries)
  {
    str = FixPath (CStdString (library.c_str ()) + "\\" + Name) ;
    if (!IsAbsolutePath (str))
    {
      if (folder == "")
        continue ;
      str = folder + "\\" + str ;
    }
    if (FileExists (str))
      return (str) ;
  }
  return (IsBuiltinInclude (builtin.c_str ()) ? builtin.c_str () : "") ;
}

void OpenFileUnderCursorClick (WPARAM wParam, LPARAM lParam)
{
  CCodeMax              *e ;
  CStdString            str ;

  if (Editor == NULL)
    return ;
  if (IncludeFilename == "")
  {
    SendMessage (hMainWindow, COPY_COMMANDLINE_MESSAGE, 0, (LPARAM) (LPCSTR) CommandLine) ;
    return ;
  }
  if ((str = FindIncludeFile (IncludeFilename, Editor->m_Tag.LongName)) == "")
  {
    PutStatusMessage (CStdString ("No text file '") + IncludeFilename + "' was found") ;
    return ;
  }
  if ((e = CreateNewEditor (str, false, true, false)) == NULL)
    return ;                                        // it was open, and is in front
  LocateRecentFile (e->m_Tag.LongName, e) ;
  str.Format ("%s,%d,%d,%d,%d,%d,%d",
              EncodeFilename(e->m_Tag.LongName).c_str(),
              e->GetLineNo (),
              e->GetColNo (),
              e->GetTopLine (),
              (int) e->GetLanguage (),
              e->GetTabSize (),
              (int) e->GetAutoIndent ()) ;
  AddToRecent (str) ;
}

void InsertMenuClick (int id)
{
  CStdString  str = InsertMenuItems [id] + ".txt" ;
  CodemaxPos  position ;

  Editor->GetPosition (&position) ;
  if (Editor->InsertFile (str, &position) != CODEMAX_SUCCESS)
    ShowErrorMessage ("", "Failed to insert file") ;
}

// opens the entry id of the recent or the older files, at the place where the file was left
static void OpenListedFile (CStdStringList &List, int id)
{
  CCodeMax    *e ;
  CStdString  str ;

  UpdateRecent () ;
  if ((str = List [id]) == "")
    return ;
  AddToRecent (str) ;
  if (SelectFile (str))
    return ;
  if ((e = CreateNewEditor(DecodeFilename(GetNextField(str)), false, true, true)) != NULL)
  {
    e->SetLineNo (atoi (GetNextField (str))) ;
    e->SetColNo (atoi (GetNextField (str))) ;
    e->SetTopLine (atoi (GetNextField (str))) ;
    e->SetLanguage ((TLanguage) atoi (GetNextField (str))) ;
    e->SetTabSize (atoi (GetNextField (str))) ;
    e->SetAutoIndent ((TAutoIndent) atoi (GetNextField (str))) ;
  }
}

void RecentFilesClick (int id)
{
  OpenListedFile (RecentFiles, id) ;
}

void OlderFilesClick (int id)
{
  OpenListedFile (OlderFiles, id) ;
}

static bool HandleCommandOf (WPARAM wParam, LPARAM lParam) ;

// The keys of pvedit.ini's settings sections that a command of the editor's menus can change ("Section/Key", "Section/*"
// for the whole section). A key bound to one of these posts the same command, and a macro runs it here too. Each key
// whose value the command changed is written as soon as it has run (SettingsChange, settings.cpp), as the Preferences
// dialog writes its own; a canceled dialog writes nothing. Elsewhere: the zoom is written as it changes
// (DisplayZoomChanged) and the Find dialog's options when it closes (CScintilla::Find). The open files, the file
// lists, the find history, the Open dialog's folder and the message pane's height are state, written at each
// render's start and at exit.
static const char * const *SettingKeys (WORD Id)
{
  static const struct { WORD Id ; const char *Keys [3] ; } Table [] =
  {
    { CM_BRACEHIGHLIGHT,          { "Display/BraceHighlight" } },
    { CM_SHOWERRORTEXT,           { "Display/ShowErrorText" } },
    { CM_LINENUMBERS,             { "Display/LineNumbers" } },
    { CM_FOLDMARGIN,              { "Display/FoldMargin" } },
    { CM_CHANGEHISTORY,           { "Display/ChangeHistory" } },
    { CM_HIGHLIGHTLINE,           { "Display/HighlightCurrentLine" } },
    { CM_HIGHLIGHTOCCURRENCES,    { "Display/HighlightOccurrences" } },
    { CM_INDENTGUIDES,            { "Display/IndentGuides" } },
    { CM_WORDWRAP,                { "Display/WordWrap" } },
    { CM_SHOWLINEENDS,            { "Display/ShowLineEnds" } },
    { CM_COMPLETEIDENTIFIERS,     { "Display/CompleteIdentifiers" } },
    { CM_SYNTAXHIGHLIGHT,         { "Editor/SyntaxHighlighting" } },
    { CM_BOOKMARKMARGIN,          { "Editor/LeftMarginVisible" } },
    { CM_AUTOLOADERRORFILE,       { "Editor/AutoLoadErrorFile" } },
    { CM_SHOWPARSEMESSAGES,       { "Editor/ShowParseMessages" } },
    { CM_CREATEBACKUPS,           { "Editor/CreateBackups" } },
    { CM_UNDOAFTERSAVE,           { "Editor/UndoAfterSave" } },
    { CM_CURSORBEYONDEOL,         { "Editor/CursorBeyondEOL" } },
    { CM_CONSTRAINCARET,          { "Editor/SelBoundsEnabled", "Editor/CursorBeyondEOL" } },   // it clears Click Beyond EOL
    { CM_OVERLAYKEYWORDEXPANSION, { "Editor/TabKeywordExpansion" } },
    { CM_AUTORELOADNEVER,         { "Editor/AutoReload" } },
    { CM_AUTORELOADASK,           { "Editor/AutoReload" } },
    { CM_AUTORELOADALWAYS,        { "Editor/AutoReload" } },
    { CM_SCROLLNONE,              { "Editor/ScrollBars" } },
    { CM_SCROLLHORIZONTAL,        { "Editor/ScrollBars" } },
    { CM_SCROLLVERTICAL,          { "Editor/ScrollBars" } },
    { CM_SCROLLBOTH,              { "Editor/ScrollBars" } },
    { CM_BLACKONWHITE,            { "Colours/*" } },                        // View > Color Scheme: either of the
    { CM_WHITEONBLACK,            { "Colours/*" } },                        // two built-in schemes sets all of [Colours]
    { CM_SHOWWHITESPACE,          { "Editor/WhiteSpaceDisplay" } },
    { CM_MULTILINETABS,           { "Editor/MultiLineTabs" } },
    { CM_PRINT,                   { "Print/*" } },                          // the Print dialog's options
    { CM_PAGESETUP,               { "Print/*" } },                          // and Page Setup's, with the margins
  } ;

  for (size_t i = 0 ; i < sizeof (Table) / sizeof (Table [0]) ; i++)
    if (Table [i].Id == Id)
      return (Table [i].Keys) ;
  return (NULL) ;
}

bool HandleCommand (WPARAM wParam, LPARAM lParam)
{
  // the entry Unix Line Ends stands for two commands: the one that changes the line ends of this file is run
  if (LOWORD (wParam) == CM_UNIXLINEENDS && Editor != NULL)
    wParam = Editor->Send (SCI_GETEOLMODE) == SC_EOL_LF ? CM_EOLCRLF : CM_EOLLF ;

  SettingsChange change (SettingKeys (LOWORD (wParam))) ;
  bool handled = HandleCommandOf (wParam, lParam) ;

  // (without its windows the program has ended behind a box, and its settings were written then)
  if (handled && hTabWindow != NULL)
    change.Write () ;
  return (handled) ;
}

static bool HandleCommandOf (WPARAM wParam, LPARAM lParam)
{
  PutStatusMessage ("") ;
  // Copy, Find, Zoom ... act on the message pane while it has the focus (msgoptions.cpp)
  if (MessagePaneCommand (LOWORD (wParam)))
    return (true) ;
  // gray in the menus, but a key or the program itself can still send it
  if (Editor != NULL && Editor->IsReadOnly () && EditCmdChanges (LOWORD (wParam)))
  {
    EditSayReadOnly () ;
    return (true) ;
  }
  MacroCommandScope scope (LOWORD (wParam)) ;     // records a whitelisted command once; nothing it sends to Scintilla

  if (LOWORD (wParam) >= CM_FIRSTRECENTFILE && LOWORD (wParam) <= CM_LASTRECENTFILE)
  {
    RecentFilesClick (LOWORD (wParam) - CM_FIRSTRECENTFILE) ;
    return (true) ;
  }

  if (LOWORD (wParam) >= CM_FIRSTOLDERFILE && LOWORD (wParam) <= CM_LASTOLDERFILE)
  {
    OlderFilesClick (LOWORD (wParam) - CM_FIRSTOLDERFILE) ;
    return (true) ;
  }

  if (LOWORD (wParam) >= CM_FIRSTWINDOW && LOWORD (wParam) <= CM_LASTWINDOW)
  {
    int i = LOWORD(wParam) - CM_FIRSTWINDOW;
    if (i > MAX_EDITORS) // NB > is correct, we don't want >= in this case
      return (true);
    if (WindowList[i] == NULL)
      return (true);
    if (WindowList[i] == MessageWinTitle)
    {
      TabCtrl_SetCurSel (hTabWindow, 0) ;
      TabIndexChanged();
    }
    else
      SelectFile (WindowList[i]) ;
    return (true) ;
  }

  // handle those messages that can be handled even if Editor == NULL
  switch (LOWORD (wParam))
  {
    case CM_SAVEALL:
         SaveAllFiles (true) ;
         return (true) ;

    case CM_OPENFILE:
         BrowseFile (true) ;
         return (true) ;

    case CM_OPENBUILTINFILE:
         OpenBuiltinFileDialog () ;
         return (true) ;

    case CM_NEWFILE:
         LoadFile (NULL) ;
         return (true) ;

    case CM_CLOSEALLFILES:
         CloseAll () ;
         return (true) ;

    case CM_CLOSEALLBUTTHIS:
         CloseAll (Editor) ;
         return (true) ;

    case CM_SHIFTLEFT:                              // Move Tab Left (MoveTabLeft, Ctrl+Shift+PageUp)
         if (Editor != NULL && Editor->m_Index > 0)
           MoveEditorTab (Editor->m_Index + 1, Editor->m_Index) ;
         return (true) ;

    case CM_SHIFTRIGHT:                             // Move Tab Right (MoveTabRight, Ctrl+Shift+PageDown)
         if (Editor != NULL && Editor->m_Index < EditorCount - 1)
           MoveEditorTab (Editor->m_Index + 1, Editor->m_Index + 2) ;
         return (true) ;

    case CM_MULTILINETABS:                          // tabs in rows, or one row that scrolls
         SetMultiLineTabs (!GetMultiLineTabs ()) ;
         SetMenuState () ;
         return (true) ;

    case CM_PAGESETUP:
         PageSetupClick () ;
         return (true) ;

    case CM_EXIT:
         SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + NotifyExitRequest, 0) ;
         return (true) ;

    case CM_KEYBINDINGS:
         ShowPreferences (ppKeyboard) ;
         return (true) ;

    case CM_PROPERTIES:
         ShowPreferences (ppEditing) ;
         return (true) ;

    case CM_PREFERENCESDIALOG:
         ShowPreferences (ppLast) ;
         return (true) ;

    case CM_CUSTOMCOLOURS:
         ShowPreferences (ppColors) ;
         return (true) ;

    case CM_EDITINSERTMENU:
         povwin::OpenFolder (hMainWindow, InsertPath) ;
         return (true) ;

    // the settings of all files: they can be changed while the messages are in front, or with no file open
    case CM_SHOWPARSEMESSAGES:
         ShowParseMessages = !ShowParseMessages ;
         return (true) ;

    case CM_AUTOLOADERRORFILE:
         AutoLoadErrorFile = !AutoLoadErrorFile ;
         return (true) ;

    case CM_CURSORBEYONDEOL:
         if (EditConfig.SelBoundsEnabled)           // the caret is kept in the text
           return (true) ;
         CursorBeyondEOL = !CursorBeyondEOL ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableSelBounds (false) ;   // UpdateVirtualSpace reads CursorBeyondEOL
         return (true) ;

    case CM_SHOWWHITESPACE:
         EditConfig.WhiteSpaceDisplay = !EditConfig.WhiteSpaceDisplay ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableWhitespaceDisplay (EditConfig.WhiteSpaceDisplay) ;
         return (true) ;

    case CM_AUTOSAVE:
         ShowPreferencesAt (pcAutoSave) ;
         return (true) ;

    case CM_CREATEBACKUPS:
         CreateBackups = !CreateBackups ;
         return (true) ;

    case CM_UNDOAFTERSAVE:
         UndoAfterSave = !UndoAfterSave ;
         return (true) ;

    case CM_CONSTRAINCARET:
         ConstrainCaretClick (wParam, lParam) ;
         return (true) ;

    case CM_OVERLAYKEYWORDEXPANSION:
         EditConfig.TabKeywordExpansion = !EditConfig.TabKeywordExpansion ;
         return (true) ;

    case CM_AUTORELOADNEVER:
    case CM_AUTORELOADASK:
    case CM_AUTORELOADALWAYS:
         AutoReload = LOWORD (wParam) - CM_AUTORELOADFIRST ;
         return (true) ;

    case CM_SCROLLNONE:
    case CM_SCROLLHORIZONTAL:
    case CM_SCROLLVERTICAL:
    case CM_SCROLLBOTH:
         ScrollBarsClick (wParam, lParam) ;
         return (true) ;

    case CM_BLACKONWHITE:
         memcpy (&EditConfig.Colours, &DefaultColours, sizeof (CodemaxColors)) ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->SetColors (&EditConfig.Colours) ;
         MessageLookChanged () ;
         return (true) ;

    case CM_WHITEONBLACK:
         memcpy (&EditConfig.Colours, &CJCColours, sizeof (CodemaxColors)) ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->SetColors (&EditConfig.Colours) ;
         MessageLookChanged () ;
         return (true) ;
  }

  if (EditCmdHandle (LOWORD (wParam)))             // the newer edit commands (editcmds.cpp)
    return (true) ;

  if (DisplayCommand (LOWORD (wParam)))             // the display's switches, zoom, fold (display.cpp)
    return (true) ;

  if (Editor == NULL)
    return (false) ;

  if (LOWORD (wParam) >= CM_FIRSTINSERTMENUITEM && LOWORD (wParam) <= CM_LASTINSERTMENUITEM)
  {
    InsertMenuClick (LOWORD (wParam) - CM_FIRSTINSERTMENUITEM) ;
    return (true) ;
  }

  switch (LOWORD (wParam))
  {
    case CM_CUT:
         Editor->Cut () ;
         return (true) ;

    case CM_COPY:
         Editor->Copy () ;
         return (true) ;

    case CM_PASTE:
         Editor->Paste () ;
         return (true) ;

    case CM_UNDO:
         Editor->Undo () ;
         return (true) ;

    case CM_REDO:
         Editor->Redo () ;
         return (true) ;

    case CM_TOGGLEBOOKMARK:
         Editor->ExecuteCommand (CODEMAX_CMD_BOOKMARKTOGGLE, 0) ;
         return (true) ;

    case CM_FIRSTBOOKMARK:
         Editor->ExecuteCommand (CODEMAX_CMD_BOOKMARKJUMPTOFIRST, 0) ;
         return (true) ;

    case CM_LASTBOOKMARK:
         Editor->ExecuteCommand (CODEMAX_CMD_BOOKMARKJUMPTOLAST, 0) ;
         return (true) ;

    case CM_NEXTBOOKMARK:
         Editor->ExecuteCommand (CODEMAX_CMD_BOOKMARKNEXT, 0) ;
         return (true) ;

    case CM_PREVIOUSBOOKMARK:
         Editor->ExecuteCommand (CODEMAX_CMD_BOOKMARKPREV, 0) ;
         return (true) ;

    case CM_CLEARALLBOOKMARKS:
         Editor->ExecuteCommand (CODEMAX_CMD_BOOKMARKCLEARALL, 0) ;
         return (true) ;

    case CM_SAVE:
         SaveFile (NULL) ;
         return (true) ;

    case CM_SAVEAS:
         SaveAsClick (wParam, lParam) ;
         return (true) ;

    case CM_CLOSEFILE:
    case CM_CLOSECURRENTFILE:
         CloseFile (NULL) ;
         return (true) ;

    case CM_SHOWFILEINFOLDER:
         if (IsOnDisk (Editor))
           povwin::ShowFileInFolder (hMainWindow, Editor->m_Tag.LongName) ;
         return (true) ;

    case CM_COPYFILEPATH:
         if (IsOnDisk (Editor))
           CopyTextToClipboard (Editor->m_Tag.LongName) ;
         return (true) ;

    case CM_PRINT:
         PrintClick () ;
         return (true) ;

    case CM_FIND:
         FindClick () ;
         return (true) ;

    case CM_REPLACE:
         ReplaceClick () ;
         return (true) ;

    case CM_FINDNEXT:
         Editor->FindNext () ;
         return (true) ;

    case CM_MATCHBRACE:
         Editor->ExecuteCommand (CODEMAX_CMD_GOTOMATCHBRACE, 0) ;
         return (true) ;

    case CM_GOTOLINE:
         Editor->GoToLine (-1) ;
         return (true) ;

    case CM_INDENTSELECTION:
         Editor->ExecuteCommand (CODEMAX_CMD_INDENTSELECTION, 0) ;
         return (true) ;

    case CM_INDENTSELECTIONPREVIOUS:
         Editor->ExecuteCommand (CODEMAX_CMD_INDENTTOPREV, 0) ;
         return (true) ;

    case CM_UNDENTSELECTION:
         Editor->ExecuteCommand (CODEMAX_CMD_UNINDENTSELECTION, 0) ;
         return (true) ;

    case CM_UPPERCASESELECTION:
         Editor->ExecuteCommand (CODEMAX_CMD_UPPERCASESELECTION, 0) ;
         return (true) ;

    case CM_LOWERCASESELECTION:
         Editor->ExecuteCommand (CODEMAX_CMD_LOWERCASESELECTION, 0) ;
         return (true) ;

    case CM_SPACESTOTABS:
         Editor->ExecuteCommand (CODEMAX_CMD_TABIFYSELECTION, 0) ;
         return (true) ;

    case CM_TABSTOSPACES:
         Editor->ExecuteCommand (CODEMAX_CMD_UNTABIFYSELECTION, 0) ;
         return (true) ;

    case CM_OPENFILEUNDERCURSOR:                    // the right-click menu's own is for the place that was clicked
         IncludeFilename = Editor->LocateIncludeFilename (Editor->GetLineNo (), Editor->GetColNo ()) ;
         if (IncludeFilename != "")
           OpenFileUnderCursorClick (wParam, lParam) ;
         else
           PutStatusMessage ("There is no name of an include file at the caret") ;
         return (true) ;

    case CM_CONTEXTHELP:
         GetContextHelp () ;
         return (true) ;

    case CM_SHOWMESSAGES:
         ToggleMessagePane () ;
         return (true) ;

    case CM_OLDERFILES:
         return (true) ;

    case CM_DELETE:
         Editor->ExecuteCommand (CODEMAX_CMD_DELETE, 0) ;
         return (true) ;

    case CM_SELECTALL:
         Editor->ExecuteCommand (CODEMAX_CMD_SELECTALL, 0) ;
         return (true) ;

    case CM_SETREPEATCOUNT:
         MacroSetRepeatCount () ;
         return (true) ;

    case CM_SETTABSIZE:
         SetTabSizeClick (wParam, lParam) ;
         return (true) ;

    case CM_INDENTSTYLENONE:
    case CM_INDENTSTYLELANGUAGE:
    case CM_INDENTSTYLECOPY:
         Editor->SetAutoIndent ((TAutoIndent) (LOWORD (wParam) - CM_INDENTSTYLEFIRST)) ;
         return (true) ;

    case CM_RECORDMACRO:
         MacroToggleRecording () ;
         return (true) ;

    case CM_PLAYMACRO1:
    case CM_PLAYMACRO2:
    case CM_PLAYMACRO3:
    case CM_PLAYMACRO4:
    case CM_PLAYMACRO5:
    case CM_PLAYMACRO6:
    case CM_PLAYMACRO7:
    case CM_PLAYMACRO8:
    case CM_PLAYMACRO9:
    case CM_PLAYMACRO10:
         MacroPlaySlot ((LOWORD (wParam) - CM_PLAYMACRO1) / (CM_PLAYMACRO2 - CM_PLAYMACRO1)) ;
         return (true) ;

    case CM_PLAYLASTMACRO:
         MacroPlaySlot (MACRO_LAST) ;
         return (true) ;
  }
  return (false) ;
}
