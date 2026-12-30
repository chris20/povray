//******************************************************************************
///
/// @file windows/pvpicsettings.cpp
///
/// The window Picture Settings (see pvpicsettings.h).
///
/// The line of options stays the only place where changes are kept. The fields show what the INI files and the line say together;
/// a change in a field writes its option into the line, or takes it out if the files say the same without it (see pvoptline.h).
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

#define POVWIN_FILE

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <htmlhelp.h>
#include <uxtheme.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvedit.h"
#include "pvfilename.h"
#include "pvfolder.h"
#include "pvoptline.h"
#include "pvpicsettings.h"
#include "pvsections.h"
#include "base/builtinfiles.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern char             command_line [_MAX_PATH * 3] ;
extern char             source_file_name [_MAX_PATH] ;
extern char             lastRenderName [_MAX_PATH] ;
extern char             lastRenderPath [_MAX_PATH] ;
extern char             lastSecondaryIniFilePath [_MAX_PATH] ;
extern char             DefaultRenderIniFileName [_MAX_PATH] ;
extern char             SecondaryRenderIniFileName [_MAX_PATH] ;
extern char             SecondaryRenderIniFileSection [SectionNameSize] ;
extern char             RegionStr [128] ;
extern char             TempRegionStr [128] ;
extern char             engineHelpPath [_MAX_PATH] ;
extern int              tb_combo_sel ;
extern HWND             toolbar_combobox ;
extern HWND             toolbar_cmdline ;
extern HH_AKLINK        hh_aklink ;

extern void init_ofn (OPENFILENAME *ofn, HWND hWnd, char *title, char *name, int maxlen, char *lastPath, char *defaultExt) ;

namespace
{

const struct
{
  char                  Letter ;
  const char            *Name ;
} FileTypes [] =
{
  { 'N', "PNG (.png)" },
  { 'J', "JPEG (.jpg)" },
  { 'E', "OpenEXR (.exr), high dynamic range" },
  { 'H', "Radiance (.hdr), high dynamic range" },
  { 'B', "BMP (.bmp)" },
  { 'T', "Targa (.tga)" },
  { 'C', "Targa, compressed (.tga)" },
  { 'P', "PPM (.ppm)" },
  { 0,   "Do not save it" }
} ;
const int               FileTypeCount = sizeof (FileTypes) / sizeof (FileTypes [0]) ;

// The controls with fields of the picture. Without a text and without a check mark: the list of the file types.
const struct FieldControl
{
  int                   Id ;
  int                   Page ;
  PictureFieldGroup     Group ;
  std::string           PictureFields::*Text ;
  bool                  PictureFields::*Check ;
} FieldControls [] =
{
  { IDC_PICWIDTH,       psPicture,      pfSize,         &PictureFields::Width,          NULL },
  { IDC_PICHEIGHT,      psPicture,      pfSize,         &PictureFields::Height,         NULL },
  { IDC_PICSMOOTH,      psPicture,      pfSmooth,       NULL,                           &PictureFields::Smooth },
  { IDC_PICTHRESHOLD,   psPicture,      pfSmooth,       &PictureFields::Threshold,      NULL },
  { IDC_PICTYPE,        psPicture,      pfFileType,     NULL,                           NULL },
  { IDC_PICFOLDER,      psPicture,      pfFileName,     &PictureFields::Folder,         NULL },
  { IDC_PICNAME,        psPicture,      pfFileName,     &PictureFields::FileName,       NULL },
  { IDC_PICPART,        psPicture,      pfPart,         NULL,                           &PictureFields::Part },
  { IDC_PICLEFT,        psPicture,      pfPart,         &PictureFields::Left,           NULL },
  { IDC_PICTOP,         psPicture,      pfPart,         &PictureFields::Top,            NULL },
  { IDC_PICRIGHT,       psPicture,      pfPart,         &PictureFields::Right,          NULL },
  { IDC_PICBOTTOM,      psPicture,      pfPart,         &PictureFields::Bottom,         NULL },
  { IDC_PICCONTINUE,    psPicture,      pfContinue,     NULL,                           &PictureFields::Continue },
  { IDC_PICPICTURES,    psAnimation,    pfPictures,     &PictureFields::Pictures,       NULL },
  { IDC_PICFIRSTCLOCK,  psAnimation,    pfClock,        &PictureFields::FirstClock,     NULL },
  { IDC_PICLASTCLOCK,   psAnimation,    pfClock,        &PictureFields::LastClock,      NULL },
  { IDC_PICSOME,        psAnimation,    pfSome,         NULL,                           &PictureFields::Some },
  { IDC_PICSOMEFROM,    psAnimation,    pfSome,         &PictureFields::SomeFrom,       NULL },
  { IDC_PICSOMETO,      psAnimation,    pfSome,         &PictureFields::SomeTo,         NULL },
  { IDC_PICLOOP,        psAnimation,    pfLoop,         NULL,                           &PictureFields::Loop }
} ;
const int               FieldControlCount = sizeof (FieldControls) / sizeof (FieldControls [0]) ;

const FieldControl *FindFieldControl (int Id)
{
  for (int i = 0 ; i < FieldControlCount ; i++)
    if (FieldControls [i].Id == Id)
      return (&FieldControls [i]) ;
  return (NULL) ;
}

std::string TextOf (HWND Control)
{
  std::vector<char>     text (GetWindowTextLength (Control) + 1) ;

  GetWindowText (Control, &text [0], (int) text.size ()) ;
  return (&text [0]) ;
}

std::string Trimmed (const std::string& Text)
{
  const size_t          start = Text.find_first_not_of (" \t") ;

  return (start == std::string::npos ? std::string () : Text.substr (start, Text.find_last_not_of (" \t") - start + 1)) ;
}

std::wstring Wide (const std::string& Text)
{
  std::vector<wchar_t>  wide (Text.size () + 1) ;

  MultiByteToWideChar (CP_ACP, 0, Text.c_str (), -1, &wide [0], (int) wide.size ()) ;
  return (&wide [0]) ;
}

// the folder in which a file is, with the separator behind it
std::string FolderOf (const std::string& File)
{
  const size_t          separator = File.find_last_of ("\\/") ;

  return (separator != std::string::npos ? File.substr (0, separator + 1) : std::string ()) ;
}

// the whole name of a file that the user has typed
std::string FullName (const std::string& File)
{
  char                  name [_MAX_PATH] ;
  const DWORD           length = File.empty () ? 0 : GetFullPathName (File.c_str (), sizeof (name), name, NULL) ;

  return (length > 0 && length < sizeof (name) ? std::string (name) : File) ;
}

// the user chooses a file; an empty text if none
std::string ChooseFile (HWND Owner, char *Title, const char *Filter, const std::string& Start)
{
  OPENFILENAME          ofn ;
  char                  name [_MAX_PATH] = "" ;
  char                  path [_MAX_PATH] ;

  strncpy (path, FolderOf (Start).c_str (), sizeof (path) - 1) ;
  path [sizeof (path) - 1] = '\0' ;
  if (path [0] != '\0')
    validatePath (path) ;
  init_ofn (&ofn, Owner, Title, name, sizeof (name), path, NULL) ;
  ofn.lpstrFilter = Filter ;
  return (ChooseOpenName (&ofn) ? std::string (name) : std::string ()) ;
}

// A render takes the names in its options from the folder of the scene, and so does the window when it reads them.
class InFolder
{
  public:
    explicit InFolder (const std::string& Folder)
    {
      if (GetCurrentDirectory (sizeof (m_Before), m_Before) == 0)
        m_Before [0] = '\0' ;
      if (!Folder.empty ())
        SetCurrentDirectory (Folder.c_str ()) ;
    }

    ~InFolder (void)
    {
      if (m_Before [0] != '\0')
        SetCurrentDirectory (m_Before) ;
    }

  private:
    char                m_Before [_MAX_PATH] ;
} ;

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SettingsWindow
{
  public:
    SettingsWindow (HWND Owner, int Page) ;

    static INT_PTR CALLBACK DialogProc (HWND Dialog, UINT Message, WPARAM wParam, LPARAM lParam) ;
    static INT_PTR CALLBACK PageProc (HWND Page, UINT Message, WPARAM wParam, LPARAM lParam) ;
    static LRESULT CALLBACK KeyHook (int Code, WPARAM wParam, LPARAM lParam) ;

  private:
    void Start (HWND Dialog) ;
    void MakePages (void) ;
    void ShowPage (int Page) ;
    HWND Control (int Id) const ;
    void SetText (int Id, const std::string& Text) ;
    void EnableField (int Id, bool On) ;

    void FilesChanged (void) ;
    void ReadSections (void) ;
    void ReadFields (int Except) ;
    void ShowFields (int Except) ;
    void ShowNote (void) ;
    void FieldChanged (const FieldControl& Which) ;
    void Command (int Id, int Code) ;

    bool TakeOver (void) ;
    bool Refuse (int Page, int Id, const std::string& Why) ;
    void OpenInEditor (const std::string& File) ;

    HWND                m_Owner ;
    HWND                m_Dialog ;
    HWND                m_Pages [psCount] ;
    int                 m_Page ;                // the one that shows
    int                 m_AskedPage ;           // the one the window was opened for, or psLast
    bool                m_Filling ;             // the program itself is changing the text of controls

    std::string         m_Source ;              // the file to render
    bool                m_SourceIsOpen ;        // it's the one in front in the editor
    std::string         m_Preset ;              // the file with the sizes
    std::string         m_Section ;             // the chosen one, with its brackets
    std::string         m_SectionsOf ;          // the file whose sections are in the list
    std::string         m_Region ;              // the part of the picture that was chosen in the render window, as the line has it
    RenderFiles         m_Files ;
    OptionLine          m_Line ;
    PictureFields       m_Fields ;
    std::string         m_Error ;               // what cannot be read in the files or in the line

    static SettingsWindow   *m_Open ;           // the window is modal, so there is one at most
    static HHOOK        m_KeyHook ;
    static int          m_LastPage ;

    friend bool povwin::PictureSettings (HWND Owner, int Page) ;
} ;

SettingsWindow          *SettingsWindow::m_Open = NULL ;
HHOOK                   SettingsWindow::m_KeyHook = NULL ;
int                     SettingsWindow::m_LastPage = psPicture ;

SettingsWindow::SettingsWindow (HWND Owner, int Page)
  : m_Owner (Owner), m_Dialog (NULL), m_Page (psLast), m_AskedPage (Page), m_Filling (true), m_SourceIsOpen (false)
{
  for (int i = 0 ; i < psCount ; i++)
    m_Pages [i] = NULL ;
}

HWND SettingsWindow::Control (int Id) const
{
  HWND                  control = GetDlgItem (m_Dialog, Id) ;

  for (int i = 0 ; control == NULL && i < psCount ; i++)
    if (m_Pages [i] != NULL)
      control = GetDlgItem (m_Pages [i], Id) ;
  return (control) ;
}

// (a text that is there already is left alone, and with it the place of the caret)
void SettingsWindow::SetText (int Id, const std::string& Text)
{
  const bool            filling = m_Filling ;

  if (TextOf (Control (Id)) == Text)
    return ;
  m_Filling = true ;
  SetWindowText (Control (Id), Text.c_str ()) ;
  // of a long name the end is worth seeing
  if (Id == IDC_PICSOURCE || Id == IDC_PICINI || Id == IDC_PICFOLDER)
    SendMessage (Control (Id), EM_SETSEL, Text.size (), Text.size ()) ;
  m_Filling = filling ;
}

// a field, and with it the text in front of it
void SettingsWindow::EnableField (int Id, bool On)
{
  HWND                  label = GetWindow (Control (Id), GW_HWNDPREV) ;
  char                  type [16] = "" ;

  EnableWindow (Control (Id), On) ;
  if (label != NULL && GetClassName (label, type, sizeof (type)) != 0 && _stricmp (type, "Static") == 0)
    EnableWindow (label, On) ;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// the pages

void SettingsWindow::MakePages (void)
{
  static const struct { int Template ; char *Title ; } pages [psCount] =
  {
    { IDD_PICPICTURE, "Picture" }, { IDD_PICANIMATION, "Animation" }, { IDD_PICFILES, "Files" }
  } ;
  HWND                  tabs = GetDlgItem (m_Dialog, IDC_PICTABS) ;
  TCITEM                item ;
  RECT                  area ;

  memset (&item, 0, sizeof (item)) ;
  item.mask = TCIF_TEXT ;
  for (int i = 0 ; i < psCount ; i++)
  {
    item.pszText = pages [i].Title ;
    TabCtrl_InsertItem (tabs, i, &item) ;
  }

  GetWindowRect (tabs, &area) ;
  MapWindowPoints (NULL, m_Dialog, (POINT *) &area, 2) ;
  TabCtrl_AdjustRect (tabs, FALSE, &area) ;
  for (int i = 0 ; i < psCount ; i++)
  {
    m_Pages [i] = CreateDialog (hInstance, MAKEINTRESOURCE (pages [i].Template), m_Dialog, (DLGPROC) PageProc) ;
    EnableThemeDialogTexture (m_Pages [i], ETDT_ENABLETAB) ;
    // in front of the tabs, and the first ones for the Tab key: then come the line and the buttons
    SetWindowPos (m_Pages [i], HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top, SWP_NOACTIVATE) ;
  }
}

void SettingsWindow::ShowPage (int Page)
{
  const HWND            focus = GetFocus () ;
  const bool            leaves = m_Page != psLast && m_Page != Page && IsChild (m_Pages [m_Page], focus) ;

  TabCtrl_SetCurSel (GetDlgItem (m_Dialog, IDC_PICTABS), Page) ;
  ShowWindow (m_Pages [Page], SW_SHOW) ;
  if (leaves)
    SendMessage (m_Dialog, WM_NEXTDLGCTL, (WPARAM) GetNextDlgTabItem (m_Pages [Page], NULL, FALSE), TRUE) ;
  for (int i = 0 ; i < psCount ; i++)
    if (i != Page)
      ShowWindow (m_Pages [i], SW_HIDE) ;
  m_Page = m_LastPage = Page ;
}

// Ctrl+Tab and Ctrl+Page Up or Down turn the pages, as in every window with tabs. (A modal dialog has a message loop of its own;
// this hook is the way into it.)
LRESULT CALLBACK SettingsWindow::KeyHook (int Code, WPARAM wParam, LPARAM lParam)
{
  const MSG             *message = (const MSG *) lParam ;

  if (Code == MSGF_DIALOGBOX && m_Open != NULL && message->message == WM_KEYDOWN && GetKeyState (VK_CONTROL) < 0 &&
      (message->wParam == VK_TAB || message->wParam == VK_NEXT || message->wParam == VK_PRIOR) && IsChild (m_Open->m_Dialog, message->hwnd))
  {
    const bool          back = message->wParam == VK_PRIOR || (message->wParam == VK_TAB && GetKeyState (VK_SHIFT) < 0) ;
    m_Open->ShowPage ((m_Open->m_Page + (back ? psCount - 1 : 1)) % psCount) ;
    return (1) ;
  }
  return (CallNextHookEx (m_KeyHook, Code, wParam, lParam)) ;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// the settings

void SettingsWindow::Start (HWND Dialog)
{
  static const char     *const region [] = { "Start_Column", "Start_Row", "End_Column", "End_Row" } ;
  const char            *open = (EditGetFlags () & EDIT_MSG_SELECTED) == 0 ? EditGetFilename (false) : NULL ;
  int                   selected = (int) SendMessage (toolbar_combobox, CB_GETCURSEL, 0, 0) ;

  m_Dialog = Dialog ;
  MakePages () ;
  for (int i = 0 ; i < FileTypeCount ; i++)
    SendMessage (Control (IDC_PICTYPE), CB_ADDSTRING, 0, (LPARAM) FileTypes [i].Name) ;
  SendMessage (Control (IDC_COMMANDLINE), EM_LIMITTEXT, sizeof (command_line) - 1, 0) ;
  SendMessage (Control (IDC_PICSOURCE), EM_LIMITTEXT, _MAX_PATH - 1, 0) ;
  SendMessage (Control (IDC_PICINI), EM_LIMITTEXT, _MAX_PATH - 1, 0) ;

  // the file in front in the editor is the one that is rendered; only if there is none, another can be chosen here
  m_SourceIsOpen = open != NULL && *open != '\0' && !pov_base::IsBuiltinFilePath (pov_base::ASCIItoUCS2String (open)) ;
  m_Source = m_SourceIsOpen ? std::string (open) : std::string (source_file_name) ;
  EnableField (IDC_PICSOURCE, !m_SourceIsOpen) ;
  EnableWindow (Control (IDC_PICSOURCEBROWSE), !m_SourceIsOpen) ;
  EnableWindow (Control (IDC_PICSOURCEEDIT), !m_SourceIsOpen) ;
  SetText (IDC_PICSOURCENOTE, m_SourceIsOpen ? "It's the one in front in the editor." : "") ;

  if (SecondaryRenderIniFileName [0] != '\0' && !hasTrailingPathSeparator (SecondaryRenderIniFileName))
    m_Preset = SecondaryRenderIniFileName ;
  m_Section = SecondaryRenderIniFileSection ;
  if (selected >= 0 && selected < SendMessage (toolbar_combobox, CB_GETCOUNT, 0, 0) - 1)        // (the last one is "More Resolutions ...")
  {
    std::vector<char>   text (SendMessage (toolbar_combobox, CB_GETLBTEXTLEN, selected, 0) + 1) ;
    SendMessage (toolbar_combobox, CB_GETLBTEXT, selected, (LPARAM) &text [0]) ;
    m_Section = &text [0] ;
  }

  m_Line = OptionLine (command_line) ;
  if (TempRegionStr [0] != '\0')
  {
    // the user has just drawn a frame in the render window: it takes the place of an earlier one
    m_Line.Replace (std::vector<std::string> (region, region + 4), OptionLine (TempRegionStr).Words ()) ;
    m_Region = TempRegionStr + 1 ;
    TempRegionStr [0] = '\0' ;
  }
  else if (RegionStr [0] != '\0' && strstr (command_line, RegionStr + 1) != NULL)
    m_Region = RegionStr + 1 ;

  SetText (IDC_PICSOURCE, m_Source) ;
  SetText (IDC_PICINI, m_Preset) ;
  SetText (IDC_COMMANDLINE, m_Line.Text ()) ;
  ReadSections () ;
  FilesChanged () ;
  m_Filling = false ;

  CenterWindowRelative (m_Owner, m_Dialog, true, true) ;
  FitWindowInWindow (NULL, m_Dialog) ;
  ShowPage (m_AskedPage != psLast ? m_AskedPage : m_LastPage) ;
  // the line is ready for typing, unless the user has asked for a page
  SendMessage (m_Dialog, WM_NEXTDLGCTL,
               (WPARAM) (m_AskedPage != psLast ? GetNextDlgTabItem (m_Pages [m_Page], NULL, FALSE) : Control (IDC_COMMANDLINE)), TRUE) ;
}

// the sections of the file with the sizes, that is, the sizes themselves
void SettingsWindow::ReadSections (void)
{
  HWND                  list = Control (IDC_PICSECTION) ;
  char                  file [_MAX_PATH] ;
  int                   chosen ;

  strncpy (file, m_Preset.c_str (), sizeof (file) - 1) ;
  file [sizeof (file) - 1] = '\0' ;
  extract_ini_sections (file, list) ;
  m_SectionsOf = m_Preset ;
  chosen = (int) SendMessage (list, CB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) m_Section.c_str ()) ;
  if (chosen >= 0)
    SendMessage (list, CB_SETCURSEL, chosen, 0) ;
  m_Section = TextOf (list) ;
  EnableField (IDC_PICSECTION, SendMessage (list, CB_GETCOUNT, 0, 0) > 0) ;
}

// Another scene, another file with sizes or another of its sections: the fields show what comes of it.
void SettingsWindow::FilesChanged (void)
{
  const size_t          start = m_Source.find_last_of ("\\/") + 1 ;     // (npos + 1 = 0)
  const std::string     name = m_Source.substr (start, m_Source.find_last_of ('.') - start) ;

  m_Files = FilesOfRender (DefaultRenderIniFileName, m_Preset, m_Section, m_Source) ;
  SendMessageW (Control (IDC_PICFOLDER), EM_SETCUEBANNER, TRUE, (LPARAM) L"the folder of the scene") ;
  SendMessageW (Control (IDC_PICNAME), EM_SETCUEBANNER, TRUE,
                (LPARAM) (name.empty () || !m_Files.Source.empty () ? std::wstring (L"the name of the scene") : Wide (name)).c_str ()) ;
  ReadFields (pfCount) ;
}

// The fields show what the files and the line say together. Those of the group in which the user types stay as they are.
void SettingsWindow::ReadFields (int Except)
{
  InFolder              folder (FolderOf (m_Source)) ;
  PictureFields         fields = FieldsOfSettings (ReadRenderSettings (m_Files, m_Line.Text (), m_Error)) ;

  if (Except != pfCount)
  {
    for (int i = 0 ; i < FieldControlCount ; i++)
    {
      const FieldControl& c = FieldControls [i] ;
      if (c.Group == Except)
      {
        if (c.Text != NULL)
          fields.*c.Text = m_Fields.*c.Text ;
        else if (c.Check != NULL)
          fields.*c.Check = m_Fields.*c.Check ;
        else
          fields.FileType = m_Fields.FileType ;
      }
    }
    // a check mark with which nothing has been left out yet stays too
    fields.Part = fields.Part || m_Fields.Part ;
    fields.Some = fields.Some || m_Fields.Some ;
  }
  m_Fields = fields ;
  ShowFields (Except) ;
  ShowNote () ;
}

void SettingsWindow::ShowFields (int Except)
{
  const bool            saved = m_Fields.FileType != 0 ;
  const bool            film = atoi (m_Fields.Pictures.c_str ()) != 1 ;
  const struct { int Id ; bool On ; } enabled [] =
  {
    { IDC_PICTHRESHOLD, m_Fields.Smooth },
    { IDC_PICFOLDER, saved }, { IDC_PICFOLDERBROWSE, saved }, { IDC_PICNAME, saved },
    { IDC_PICLEFT, m_Fields.Part }, { IDC_PICTOP, m_Fields.Part }, { IDC_PICRIGHT, m_Fields.Part }, { IDC_PICBOTTOM, m_Fields.Part },
    { IDC_PICFIRSTCLOCK, film }, { IDC_PICLASTCLOCK, film }, { IDC_PICSOME, film }, { IDC_PICLOOP, film },
    { IDC_PICSOMEFROM, film && m_Fields.Some }, { IDC_PICSOMETO, film && m_Fields.Some }
  } ;

  for (int i = 0 ; i < FieldControlCount ; i++)
  {
    const FieldControl& c = FieldControls [i] ;
    if (c.Check != NULL)
      SendMessage (Control (c.Id), BM_SETCHECK, m_Fields.*c.Check ? BST_CHECKED : BST_UNCHECKED, 0) ;
    else if (c.Group != Except && c.Text != NULL)
      SetText (c.Id, m_Fields.*c.Text) ;
    else if (c.Text == NULL)
      for (int j = 0 ; j < FileTypeCount ; j++)
        if (FileTypes [j].Letter == m_Fields.FileType)
          SendMessage (Control (c.Id), CB_SETCURSEL, j, 0) ;
  }
  for (int i = 0 ; i < sizeof (enabled) / sizeof (enabled [0]) ; i++)
    EnableField (enabled [i].Id, enabled [i].On) ;
}

// Under the line: what is wrong, or else what the line is for.
void SettingsWindow::ShowNote (void)
{
  std::string           note ;

  for (int i = 0 ; i < pfCount && note.empty () ; i++)
    note = FieldsWrong ((PictureFieldGroup) i, m_Fields) ;
  if (note.empty ())
    note = m_Error ;
  if (note.empty ())
    note = "What you change in the fields above is written into this line. You can also type any other option here." ;
  SetText (IDC_PICNOTE, note) ;
}

void SettingsWindow::FieldChanged (const FieldControl& Which)
{
  for (int i = 0 ; i < FieldControlCount ; i++)
  {
    const FieldControl& c = FieldControls [i] ;
    if (c.Group != Which.Group)
      continue ;
    if (c.Text != NULL)
      m_Fields.*c.Text = TextOf (Control (c.Id)) ;
    else if (c.Check != NULL)
      m_Fields.*c.Check = SendMessage (Control (c.Id), BM_GETCHECK, 0, 0) == BST_CHECKED ;
    else
    {
      const int type = (int) SendMessage (Control (c.Id), CB_GETCURSEL, 0, 0) ;
      if (type >= 0 && type < FileTypeCount)
        m_Fields.FileType = FileTypes [type].Letter ;
    }
  }
  if (FieldsWrong (Which.Group, m_Fields).empty ())
  {
    InFolder            folder (FolderOf (m_Source)) ;
    FieldsIntoLine (Which.Group, m_Fields, m_Files, m_Line) ;
    SetText (IDC_COMMANDLINE, m_Line.Text ()) ;
  }
  ReadFields (Which.Group) ;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// the end

// Something cannot be used as it is: the user learns what, and where it stands.
bool SettingsWindow::Refuse (int Page, int Id, const std::string& Why)
{
  if (Page != psLast)
    ShowPage (Page) ;
  SendMessage (m_Dialog, WM_NEXTDLGCTL, (WPARAM) Control (Id), TRUE) ;
  MessageBox (m_Dialog, Why.c_str (), "Picture Settings", MB_OK | MB_ICONEXCLAMATION) ;
  return (false) ;
}

bool SettingsWindow::TakeOver (void)
{
  const std::string     source = FullName (m_Source) ;
  const std::string     preset = FullName (m_Preset) ;

  for (int i = 0 ; i < FieldControlCount ; i++)
  {
    // (at the first field with a text of a group that is wrong)
    const std::string wrong = FieldControls [i].Text != NULL ? FieldsWrong (FieldControls [i].Group, m_Fields) : std::string () ;
    if (!wrong.empty ())
      return (Refuse (FieldControls [i].Page, FieldControls [i].Id, wrong)) ;
  }
  if (m_Line.Text ().size () >= sizeof (command_line))
    return (Refuse (psLast, IDC_COMMANDLINE, "The line of options is too long.")) ;

  strcpy (source_file_name, source.c_str ()) ;
  splitpath (source_file_name, lastRenderPath, lastRenderName) ;
  validatePath (lastRenderPath) ;

  strcpy (SecondaryRenderIniFileName, preset.c_str ()) ;
  if (!preset.empty ())
  {
    splitpath (SecondaryRenderIniFileName, lastSecondaryIniFilePath, NULL) ;
    validatePath (lastSecondaryIniFilePath) ;
  }
  strncpy (SecondaryRenderIniFileSection, m_Section.c_str (), sizeof (SecondaryRenderIniFileSection) - 1) ;
  SecondaryRenderIniFileSection [sizeof (SecondaryRenderIniFileSection) - 1] = '\0' ;

  strcpy (command_line, m_Line.Text ().c_str ()) ;
  if (!m_Region.empty ())
    sprintf (RegionStr, strstr (command_line, m_Region.c_str ()) != NULL ? " %s" : "", m_Region.c_str ()) ;

  // the toolbar shows the same
  SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
  extract_ini_sections_ex (SecondaryRenderIniFileName, toolbar_combobox) ;
  SendMessage (toolbar_combobox, CB_ADDSTRING, 0, (LPARAM) "More Resolutions ...") ;
  tb_combo_sel = select_combo_item_ex (toolbar_combobox, SecondaryRenderIniFileSection) ;
  if (tb_combo_sel == -1)
    tb_combo_sel = 0 ;
  return (true) ;
}

void SettingsWindow::OpenInEditor (const std::string& File)
{
  char                  name [_MAX_PATH] ;

  strncpy (name, FullName (File).c_str (), sizeof (name) - 1) ;
  name [sizeof (name) - 1] = '\0' ;
  if (name [0] != '\0' && TakeOver () && EditOpenFile (name))
    EndDialog (m_Dialog, false) ;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SettingsWindow::Command (int Id, int Code)
{
  const FieldControl    *field = FindFieldControl (Id) ;
  std::string           chosen ;

  if (m_Filling)
    return ;
  if (field != NULL)
  {
    if (Code == (field->Text != NULL ? EN_CHANGE : field->Check != NULL ? BN_CLICKED : CBN_SELCHANGE))
      FieldChanged (*field) ;
    return ;
  }

  switch (Id)
  {
    case IDC_COMMANDLINE :
         if (Code == EN_CHANGE)
         {
           m_Line = OptionLine (TextOf (Control (Id))) ;
           ReadFields (pfCount) ;
         }
         break ;

    case IDC_PICFOLDERBROWSE :
         {
           InFolder folder (FolderOf (m_Source)) ;
           chosen = ChooseFolder (m_Dialog, L"Choose the Folder for the Picture",
                                  FullName (m_Fields.Folder.empty () ? FolderOf (m_Source) : m_Fields.Folder)) ;
         }
         if (!chosen.empty ())
           SetWindowText (Control (IDC_PICFOLDER), _stricmp (chosen.c_str (), FolderOf (m_Source).c_str ()) == 0 ? "" : chosen.c_str ()) ;
         break ;

    case IDC_PICSOURCE :
         if (Code == EN_CHANGE)
         {
           m_Source = Trimmed (TextOf (Control (Id))) ;
           FilesChanged () ;
         }
         break ;

    case IDC_PICSOURCEBROWSE :
         chosen = ChooseFile (m_Dialog, "Choose the Scene",
                              "Scenes and INI files (*.pov;*.ini)\0*.pov;*.ini\0Scenes (*.pov)\0*.pov\0INI files (*.ini)\0*.ini\0All files (*.*)\0*.*\0",
                              m_Source) ;
         if (!chosen.empty ())
           SetWindowText (Control (IDC_PICSOURCE), chosen.c_str ()) ;
         break ;

    case IDC_PICSOURCEEDIT :
         OpenInEditor (m_Source) ;
         break ;

    case IDC_PICINI :
         if (Code == EN_CHANGE)
         {
           m_Preset = Trimmed (TextOf (Control (Id))) ;
           if (_stricmp (m_Preset.c_str (), m_SectionsOf.c_str ()) != 0)
             ReadSections () ;
           FilesChanged () ;
         }
         break ;

    case IDC_PICINIDEFAULT :
         SetWindowText (Control (IDC_PICINI), (std::string (SettingsPath) + "quickres.ini").c_str ()) ;
         break ;

    case IDC_PICINIBROWSE :
         chosen = ChooseFile (m_Dialog, "Choose the INI File", "INI files (*.ini)\0*.ini\0All files (*.*)\0*.*\0",
                              m_Preset.empty () ? std::string (lastSecondaryIniFilePath) + "\\" : m_Preset) ;
         if (!chosen.empty ())
           SetWindowText (Control (IDC_PICINI), chosen.c_str ()) ;
         break ;

    case IDC_PICINIEDIT :
         OpenInEditor (m_Preset) ;
         break ;

    case IDC_PICSECTION :
         if (Code == CBN_DROPDOWN)
           ReadSections () ;                    // the file may have been changed in the meantime
         else if (Code == CBN_SELCHANGE)
         {
           m_Section = TextOf (Control (Id)) ;
           FilesChanged () ;
         }
         break ;

    case IDC_RENDER :
         if (TakeOver () && EditSaveModified (NULL) != 0)
           EndDialog (m_Dialog, true) ;
         break ;

    case IDC_SET :
         if (TakeOver ())
           EndDialog (m_Dialog, false) ;
         break ;

    case IDC_COMMANDHELP :
         hh_aklink.pszKeywords = "command-line dialog" ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         break ;

    case IDCANCEL :
         EndDialog (m_Dialog, false) ;
         break ;
  }
}

INT_PTR CALLBACK SettingsWindow::DialogProc (HWND Dialog, UINT Message, WPARAM wParam, LPARAM lParam)
{
  switch (Message)
  {
    case WM_INITDIALOG :
         m_Open = (SettingsWindow *) lParam ;
         m_Open->Start (Dialog) ;
         return (FALSE) ;                       // the focus is where it belongs

    case WM_NOTIFY :
         if (m_Open != NULL && ((NMHDR *) lParam)->idFrom == IDC_PICTABS && ((NMHDR *) lParam)->code == TCN_SELCHANGE)
           m_Open->ShowPage (TabCtrl_GetCurSel (((NMHDR *) lParam)->hwndFrom)) ;
         return (FALSE) ;

    case WM_COMMAND :
         if (m_Open != NULL)
           m_Open->Command (LOWORD (wParam), HIWORD (wParam)) ;
         return (TRUE) ;
  }
  return (FALSE) ;
}

INT_PTR CALLBACK SettingsWindow::PageProc (HWND Page, UINT Message, WPARAM wParam, LPARAM lParam)
{
  if (Message == WM_INITDIALOG)
    return (FALSE) ;
  if (Message == WM_COMMAND && m_Open != NULL)
  {
    m_Open->Command (LOWORD (wParam), HIWORD (wParam)) ;
    return (TRUE) ;
  }
  return (FALSE) ;
}

}

bool PictureSettings (HWND Owner, int Page)
{
  SettingsWindow        window (Owner, Page) ;
  INT_PTR               render ;

  hh_aklink.pszKeywords = "command-line options" ;
  SettingsWindow::m_KeyHook = SetWindowsHookEx (WH_MSGFILTER, SettingsWindow::KeyHook, NULL, GetCurrentThreadId ()) ;
  render = DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_PICSETTINGS), Owner, (DLGPROC) SettingsWindow::DialogProc, (LPARAM) &window) ;
  if (SettingsWindow::m_KeyHook != NULL)
    UnhookWindowsHookEx (SettingsWindow::m_KeyHook) ;
  SettingsWindow::m_KeyHook = NULL ;
  SettingsWindow::m_Open = NULL ;
  return (render == TRUE) ;
}

}
