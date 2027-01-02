//******************************************************************************
///
/// @file windows/cmedit/msgoptions.cpp
///
/// The editor's side of the message pane: its settings (the Messages page of
/// the Preferences, its look from the editor's colour scheme and font) and
/// the commands that act on the pane when it has the focus.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2018 Persistence of Vision Raytracer Pty. Ltd.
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

// The pane's settings are in [Messages] of pvedit.ini (msgsettings.cpp reads and writes them). The host owns the pane
// and the kinds of block; it hands over the description of the kinds once (SetMessageHost) and is told to apply the
// settings again whenever one of them, the editor's colour scheme or the editor's font changes.

#include "cmedit.h"
#include "cscintilla.h"
#include "settings.h"
#include "menusupport.h"
#include "editorinterface.h"
#include "keymap.h"
#include "options.h"
#include "msgpane.h"
#include "msgsettings.h"
#include "..\pvdpi.h"
#include "..\pvprefs.h"

#include <string>
#include <vector>

extern HWND             hMainWindow ;
extern HWND             hTabWindow ;
extern HINSTANCE        hInstance ;
extern CCodeMax         *Editor ;
extern EditConfigStruct EditConfig ;

namespace
{

const MessageHost       *Host ;

// the rows of the table of colours and weights: the kinds, then header lines
const int               HeaderRow = mpkCount ;
const int               RowCount = mpkCount + 1 ;
const char              *RowLabels [RowCount] =
{
  "Normal text", "Warnings", "Errors", "Debug output", "Divider lines", "Header lines"
} ;

const int               Weights [] = { 300, 400, 600, 700 } ;
const char              *WeightNames [] = { "Light", "Normal", "Semi-bold", "Bold" } ;
const int               WeightCount = sizeof (Weights) / sizeof (Weights [0]) ;
// a kind's list starts with this entry (its Weight<Kind> key absent); header lines have a weight of their own always
const char              FontsOwn [] = "Font's own" ;

MessageSettings         Settings ;                  // as the file has them (ReadSettings)
bool                    Loading ;
COLORREF                CustomColours [16] ;

std::string IniFile (void)
{
  return ((LPCSTR) EditIniFile (EDIT_INI_NAME)) ;
}

COLORREF SchemeColour (COLORREF c, int sysColour)
{
  return (c == CLR_INVALID ? GetSysColor (sysColour) : c) ;
}

// the editor's colour scheme as the pane uses it: its background, and a colour for each kind of line
COLORREF SchemeBackground (COLORREF scheme [mpkCount])
{
  const CodemaxColors &c = EditConfig.Colours ;
  COLORREF back = SchemeColour (c.WindowBackground, COLOR_WINDOW) ;
  COLORREF text = SchemeColour (c.TextForeground, COLOR_WINDOWTEXT) ;
  COLORREF directive = c.ScopeKeywordForeground == CLR_INVALID ? text : c.ScopeKeywordForeground ;

  MessageSchemeColours (back, text, directive, scheme) ;
  return (back) ;
}

void Changed (void)
{
  if (Host != NULL && Host->Apply != NULL)
    Host->Apply () ;
}

void WriteSettings (void)
{
  if (!MessageSettingsWrite (IniFile ().c_str (), &Settings))
    EditReportWriteFailure (IniFile ().c_str ()) ;
  Changed () ;
}

int WeightIndex (int weight)
{
  int best = 0 ;
  for (int i = 1 ; i < WeightCount ; i++)
    if (abs (Weights [i] - weight) < abs (Weights [best] - weight))
      best = i ;
  return (best) ;
}

// the weight of the pane's font: the editor's while the pane uses the editor's font (as MessageSettingsToStyle)
int FontWeightInUse (void)
{
  if (!Settings.FontName.empty () || EditConfig.FontWeight < 100 || EditConfig.FontWeight > 900)
    return (FW_NORMAL) ;
  return (EditConfig.FontWeight) ;
}

// the weight a row's text is drawn in
int RowWeight (int row, int fontWeight)
{
  if (row == HeaderRow)
    return (Settings.HeaderWeight) ;
  return (Settings.Weights [row] != MessageWeightDefault ? Settings.Weights [row] : fontWeight) ;
}

// the colour a row's text is drawn in: its own, or the scheme's (header lines: normal text's)
COLORREF RowColour (int row)
{
  COLORREF    scheme [mpkCount] ;

  SchemeBackground (scheme) ;
  if (row == HeaderRow)
    return (Settings.HeaderColourSet ? Settings.HeaderColour : Settings.ColourSet [mpkNormal] ? Settings.Colours [mpkNormal] : scheme [mpkNormal]) ;
  return (Settings.ColourSet [row] ? Settings.Colours [row] : scheme [row]) ;
}

bool RowColourSet (int row)
{
  return (row == HeaderRow ? Settings.HeaderColourSet : Settings.ColourSet [row]) ;
}

void SetRowColour (int row, bool set, COLORREF colour)
{
  if (row == HeaderRow)
  {
    Settings.HeaderColourSet = set ;
    Settings.HeaderColour = colour ;
  }
  else
  {
    Settings.ColourSet [row] = set ;
    Settings.Colours [row] = colour ;
  }
}

std::string FontText (void)
{
  bool        own = !Settings.FontName.empty () ;
  int         centi = Settings.FontSizeCenti > 0 ? Settings.FontSizeCenti : EditConfig.FontSizeCenti ;
  std::string s = own ? Settings.FontName : std::string ((LPCSTR) EditConfig.FontFace) ;

  s += ", " + std::string ((LPCSTR) CentiPointsToText (centi > 0 ? centi : DEF_FONTSIZECENTI)) + " pt" ;
  if (!own && Settings.FontSizeCenti <= 0)
    s += " (the editor's)" ;
  return (s) ;
}

// a swatch: a sample of the row's text in its colour and weight on the pane's background
void DrawSwatch (const DRAWITEMSTRUCT *di)
{
  int         row = (int) di->CtlID - IDC_MSG_SWATCH ;
  COLORREF    scheme [mpkCount] ;
  COLORREF    back = SchemeBackground (scheme) ;
  RECT        r = di->rcItem ;
  LOGFONT     lf ;

  DrawFrameControl (di->hDC, &r, DFC_BUTTON, DFCS_BUTTONPUSH | ((di->itemState & ODS_SELECTED) ? DFCS_PUSHED : 0)) ;
  InflateRect (&r, -3, -3) ;
  HBRUSH b = CreateSolidBrush (back) ;
  FillRect (di->hDC, &r, b) ;
  DeleteObject (b) ;
  HFONT dlgFont = (HFONT) SendMessage (di->hwndItem, WM_GETFONT, 0, 0) ;
  GetObject (dlgFont != NULL ? dlgFont : GetStockObject (DEFAULT_GUI_FONT), sizeof (lf), &lf) ;
  lf.lfWeight = RowWeight (row, FontWeightInUse ()) ;
  HFONT font = CreateFontIndirect (&lf) ;
  HGDIOBJ old = SelectObject (di->hDC, font) ;
  SetBkMode (di->hDC, TRANSPARENT) ;
  SetTextColor (di->hDC, RowColour (row)) ;
  if (row == mpkDivider)
  {
    // a divider is a rule, not text
    RECT line = { r.left + 3, (r.top + r.bottom) / 2, r.right - 3, (r.top + r.bottom) / 2 + 1 } ;
    HBRUSH lb = CreateSolidBrush (RowColour (row)) ;
    FillRect (di->hDC, &line, lb) ;
    DeleteObject (lb) ;
  }
  else
    DrawText (di->hDC, "Sample", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX) ;
  SelectObject (di->hDC, old) ;
  DeleteObject (font) ;
  if (di->itemState & ODS_FOCUS)
  {
    RECT f = di->rcItem ;
    InflateRect (&f, -2, -2) ;
    DrawFocusRect (di->hDC, &f) ;
  }
}

// pvedit.ini's date and size, to see whether somebody else has written it (the editor, the pane's zoom)
std::string FileStamp (void)
{
  WIN32_FILE_ATTRIBUTE_DATA data ;

  if (!GetFileAttributesEx (IniFile ().c_str (), GetFileExInfoStandard, &data))
    return ("") ;
  return (std::string ((const char *) &data.ftLastWriteTime, sizeof (data.ftLastWriteTime)) + std::to_string (data.nFileSizeLow)) ;
}

// Settings as the file has them now. (It is read again only when it was written: the Preferences ask several times a second.)
void ReadSettings (void)
{
  static std::string  read ;
  std::string         stamp = IniFile () + FileStamp () ;

  if (read != stamp)
    MessageSettingsRead (IniFile ().c_str (), &Settings) ;
  read = stamp ;
  if (Host != NULL && Host->Remember != NULL)
    Settings.RememberStates = *Host->Remember ;
}

// ---- the colours and weights of the kinds of line: a row each, with a tick for a colour of its own, a sample and a weight

std::string LookShown ;                             // what the part was drawn from

std::string LookNow (void)
{
  ReadSettings () ;
  return (FileStamp () + std::string ((const char *) &EditConfig.Colours, sizeof (EditConfig.Colours)) + std::to_string (EditConfig.FontWeight)) ;
}

void ShowLook (HWND part)
{
  Loading = true ;
  LookShown = LookNow () ;
  for (int row = 0 ; row < RowCount ; row++)
  {
    CheckDlgButton (part, IDC_MSG_OWN + row, RowColourSet (row) ? BST_CHECKED : BST_UNCHECKED) ;
    InvalidateRect (GetDlgItem (part, IDC_MSG_SWATCH + row), NULL, TRUE) ;
    int sel = row == HeaderRow ? WeightIndex (Settings.HeaderWeight) :
              Settings.Weights [row] == MessageWeightDefault ? 0 : 1 + WeightIndex (Settings.Weights [row]) ;
    SendDlgItemMessage (part, IDC_MSG_WEIGHT + row, CB_SETCURSEL, sel, 0) ;
  }
  Loading = false ;
}

void ChooseRowColour (HWND part, int row)
{
  CHOOSECOLOR cc ;

  memset (&cc, 0, sizeof (cc)) ;
  cc.lStructSize = sizeof (cc) ;
  cc.hwndOwner = GetAncestor (part, GA_ROOT) ;
  cc.rgbResult = RowColour (row) ;
  cc.lpCustColors = CustomColours ;
  cc.Flags = CC_RGBINIT | CC_FULLOPEN ;
  if (!povwin::PreferencesAsk ([&cc] { return (ChooseColor (&cc)) ; }))
    return ;
  ReadSettings () ;
  SetRowColour (row, true, cc.rgbResult) ;
  WriteSettings () ;
  ShowLook (part) ;
}

// ---- which blocks are open at first: a tick for each kind that the host describes

void WriteBlocks (void)
{
  if (Host != NULL && !MessageBlocksWrite (IniFile ().c_str (), Host->Blocks, Host->BlockCount))
    EditReportWriteFailure (IniFile ().c_str ()) ;
}

void ShowBlocks (HWND part)
{
  for (int i = 0 ; Host != NULL && i < Host->BlockCount && IDC_MSG_BLOCKFIRST + i <= IDC_MSG_BLOCKLAST ; i++)
    if (Host->Blocks [i].Value != NULL && (IsDlgButtonChecked (part, IDC_MSG_BLOCKFIRST + i) == BST_CHECKED) != *Host->Blocks [i].Value)
      CheckDlgButton (part, IDC_MSG_BLOCKFIRST + i, *Host->Blocks [i].Value ? BST_CHECKED : BST_UNCHECKED) ;
}

bool StartsGroup (int i)
{
  const char *group = Host->Blocks [i].Group ;

  return (group != NULL && (i == 0 || Host->Blocks [i - 1].Group == NULL || strcmp (Host->Blocks [i - 1].Group, group) != 0)) ;
}

// The ticks in two columns, a group's below its title. The second column begins with the group that makes them most even.
void CreateBlockSwitches (HWND part)
{
  HFONT       font = (HFONT) SendMessage (part, WM_GETFONT, 0, 0) ;
  RECT        unit = { 0, 0, 169, 12 } ;            // the width of a column and the height of a line in dialog units
  RECT        size = { 0, 0, 10, 10 } ;             // the indent below a title, and the height of a tick
  int         count = Host != NULL ? min (Host->BlockCount, IDC_MSG_BLOCKLAST - IDC_MSG_BLOCKFIRST + 1) : 0 ;
  int         lines = 0 ;
  int         second = count ;
  int         best = 0 ;
  int         x = 0 ;
  int         y = 0 ;

  MapDialogRect (part, &unit) ;
  MapDialogRect (part, &size) ;
  for (int i = 0 ; i < count ; i++)
    lines += StartsGroup (i) ? 2 : 1 ;
  best = lines ;
  for (int i = 0, line = 0 ; i < count ; i++)
  {
    if (StartsGroup (i) && max (line, lines - line) < best)
    {
      best = max (line, lines - line) ;
      second = i ;
    }
    line += StartsGroup (i) ? 2 : 1 ;
  }
  for (int i = 0 ; i < count ; i++)
  {
    const MessageBlockSwitch &b = Host->Blocks [i] ;
    int indent = b.Group != NULL ? size.right : 0 ;
    if (i == second)
    {
      x = unit.right ;
      y = 0 ;
    }
    if (StartsGroup (i))
    {
      HWND title = CreateWindowEx (0, "STATIC", b.Group, WS_CHILD | WS_VISIBLE | SS_NOPREFIX, x, y, unit.right - size.right, size.bottom, part,
                                   (HMENU) (INT_PTR) IDC_STATIC, hInstance, NULL) ;
      SendMessage (title, WM_SETFONT, (WPARAM) font, FALSE) ;
      y += unit.bottom ;
    }
    HWND tick = CreateWindowEx (0, "BUTTON", b.Label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, x + indent, y,
                                unit.right - indent - size.right, size.bottom, part, (HMENU) (INT_PTR) (IDC_MSG_BLOCKFIRST + i), hInstance, NULL) ;
    SendMessage (tick, WM_SETFONT, (WPARAM) font, FALSE) ;
    y += unit.bottom ;
  }
}

}

//------------------------------------------------------------------------------------------------------------------------
// the host's side

void SetMessageHost (const MessageHost *host)
{
  Host = host ;
  if (Host == NULL)
    return ;
  std::string ini = IniFile () ;
  MessageBlocksRead (ini.c_str (), Host->Blocks, Host->BlockCount) ;
  MessageSettings s ;
  MessageSettingsRead (ini.c_str (), &s) ;
  if (Host->Remember != NULL)
    *Host->Remember = s.RememberStates ;
}

void SaveMessageBlocks (void)
{
  WriteBlocks () ;
}

// The old message window's font, once: if it was not the old default, it becomes the pane's font.
// Whether the old font is still to be looked at (the host reads the old keys only then). Not while there is no settings file: this would
// make one, and RestoreState () takes a file that is there for one that has the editor's settings.
bool MessageOldFontPending (void)
{
  const std::string ini = IniFile () ;
  return (GetFileAttributesA (ini.c_str ()) != INVALID_FILE_ATTRIBUTES && !MessageOldFontRead (ini.c_str ())) ;
}

void CarryOverMessageFont (const char *Face, int SizeCenti, bool IsDefault)
{
  std::string ini = IniFile () ;

  if (!MessageOldFontPending ())
    return ;
  if (!IsDefault && Face != NULL && *Face != '\0' && SizeCenti >= 100 && SizeCenti <= 7200)
  {
    MessageSettings s ;
    MessageSettingsRead (ini.c_str (), &s) ;
    s.FontName = Face ;
    s.FontSizeCenti = SizeCenti ;
    MessageSettingsWrite (ini.c_str (), &s) ;
  }
  MessageSetOldFontRead (ini.c_str ()) ;
}

// What follows takes the settings from memory, unless the file has been changed (ReadSettings): if they cannot be written, they are kept
// until the program ends, as EditReportWriteFailure says.

// the pane's zoom changed (a key, the wheel with Ctrl, the settings applied): kept in [Messages] Zoom for the next run.
// Only that key is written: the pane's other settings stay as the user left them (a key not in the file is not written
// with its default).
void SaveMessagePaneZoom (int Zoom)
{
  if (Zoom < MessagePaneMinZoom || Zoom > MessagePaneMaxZoom)
    return ;
  ReadSettings () ;
  if (Settings.Zoom == Zoom)
    return ;
  Settings.Zoom = Zoom ;
  if (!MessageZoomWrite (IniFile ().c_str (), Zoom))
    EditReportWriteFailure (IniFile ().c_str ()) ;
}

int GetMessageMaxLines (void)
{
  ReadSettings () ;
  return (Settings.MaxLines) ;
}

// The pane's look from [Messages], the editor's font and its colour scheme
void GetMessageLook (MessagePaneStyle *Style)
{
  static std::string    font ;
  COLORREF              scheme [mpkCount] ;

  if (Style == NULL)
    return ;
  ReadSettings () ;
  COLORREF back = SchemeBackground (scheme) ;
  MessageSettingsToStyle (&Settings, EditConfig.FontFace, EditConfig.FontSizeCenti, EditConfig.FontWeight, back, scheme, Style, &font) ;
}

void MessageLookChanged (void)
{
  Changed () ;
}

//------------------------------------------------------------------------------------------------------------------------
// commands

// The pane is what the commands below act on while it has the focus, and on the Messages tab, where it is all there is
bool MessagePaneIsTarget (void)
{
  if (MessagePaneWindow () == NULL)
    return (false) ;
  return (MessagePaneHasFocus () || (Editor == NULL && hTabWindow != NULL && TabCtrl_GetCurSel (hTabWindow) == 0)) ;
}

bool MessagePaneCommand (WORD Id)
{
  if (!MessagePaneIsTarget ())
    return (false) ;
  switch (Id)
  {
    case CM_COPY :          MessagePaneCopy (false) ; return (true) ;
    case CM_SELECTALL :     MessagePaneSelectAll () ; return (true) ;
    case CM_FIND :          MessagePaneFindDialog () ; return (true) ;
    case CM_FINDNEXT :      MessagePaneFindNext (false) ; return (true) ;
    case CM_FINDPREVIOUS :  MessagePaneFindNext (true) ; return (true) ;
    case CM_ZOOMIN :        MessagePaneZoom (1) ; return (true) ;
    case CM_ZOOMOUT :       MessagePaneZoom (-1) ; return (true) ;
    case CM_ZOOMRESET :     MessagePaneZoom (0) ; return (true) ;
    case CM_FOLDALL :       MessagePaneFoldAll (false) ; return (true) ;
    case CM_UNFOLDALL :     MessagePaneFoldAll (true) ; return (true) ;

    // the pane is read-only: these would otherwise change the editor behind it
    case CM_CUT :
    case CM_PASTE :
    case CM_DELETE :
    case CM_UNDO :
    case CM_REDO :
         return (true) ;
  }
  return (false) ;
}

// a command that does not act on the text at the caret of the file in front: of the files, the tabs and what is shown
static bool NeedsNoCaret (const EditCommand &Command)
{
  if (Command.Category == ccView)
    return (Command.Post != CM_TOGGLEFOLD && (Command.Post < CM_FOLDLEVEL1 || Command.Post > CM_FOLDLEVEL3)) ;
  return (Command.Category == ccFile || Command.Category == ccWindow) ;
}

// A key pressed in the pane: the commands above by the keys the user has bound to them (pvedit-keys.ini), as in an
// editor, and those that need no caret, if they can be chosen in the menus. They are posted, so that they arrive as menu
// commands do.
bool MessagePaneKey (UINT Vk)
{
  static const struct { const char *Name ; WORD Id ; } commands [] =
  {
    { "Copy", CM_COPY }, { "SelectAll", CM_SELECTALL }, { "Find", CM_FIND }, { "FindNext", CM_FINDNEXT },
    { "FindPrevious", CM_FINDPREVIOUS }, { "ZoomIn", CM_ZOOMIN }, { "ZoomOut", CM_ZOOMOUT },
    { "ZoomReset", CM_ZOOMRESET }, { "FoldAll", CM_FOLDALL }, { "UnfoldAll", CM_UNFOLDALL },
  } ;
  BYTE        mods = 0 ;

  if (TypedWithAltGr (Vk))
    return (false) ;
  if (GetKeyState (VK_CONTROL) < 0)
    mods |= HOTKEYF_CONTROL ;
  if (GetKeyState (VK_SHIFT) < 0)
    mods |= HOTKEYF_SHIFT ;
  if (GetKeyState (VK_MENU) < 0)
    mods |= HOTKEYF_ALT ;
  int at = FindKey (ActiveKeys, mods, Vk) ;
  if (at < 0 || FindSystemKey (mods, Vk) >= 0)
    return (false) ;
  const char *name = EditCommands [ActiveKeys [at].Command].Name ;
  for (size_t i = 0 ; i < sizeof (commands) / sizeof (commands [0]) ; i++)
  {
    if (strcmp (name, commands [i].Name) == 0)
    {
      PostMessage (hMainWindow, WM_COMMAND, commands [i].Id, 0) ;
      return (true) ;
    }
  }
  const EditCommand &command = EditCommands [ActiveKeys [at].Command] ;
  if (!NeedsNoCaret (command) || command.Post == 0 || !MenuCommandEnabled (command.Post))
    return (false) ;
  PostMessage (hMainWindow, WM_COMMAND, command.Post, 0) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the page Messages of the Preferences

int MessageOptionValue (int Which)
{
  ReadSettings () ;
  switch (Which)
  {
    case moWrap :       return (Settings.Wrap) ;
    case moIndent :     return (Settings.Indent) ;
    case moWrapWidth :  return (Settings.WrapWidth) ;
    case moMaxLines :   return (Settings.MaxLines) ;
    case moRemember :   return (Settings.RememberStates) ;
  }
  return (0) ;
}

int MessageOptionDefault (int Which)
{
  MessageSettings d ;

  MessageSettingsDefaults (&d) ;
  switch (Which)
  {
    case moWrap :       return (d.Wrap) ;
    case moIndent :     return (d.Indent) ;
    case moWrapWidth :  return (d.WrapWidth) ;
    case moMaxLines :   return (d.MaxLines) ;
    case moRemember :   return (d.RememberStates) ;
  }
  return (0) ;
}

bool MessageOptionApply (int Which, int Value)
{
  static const int ranges [moCount] [2] =
  {
    { 0, 1 }, { 0, MessagePaneMaxIndent }, { 0, MessagePaneMaxWrapWidth }, { MessagePaneMinMaxLines, MessagePaneMaxMaxLines }, { 0, 1 }
  } ;

  if (Which < 0 || Which >= moCount || Value < ranges [Which] [0] || Value > ranges [Which] [1])
    return (false) ;
  ReadSettings () ;
  switch (Which)
  {
    case moWrap :       Settings.Wrap = Value != 0 ; break ;
    case moIndent :     Settings.Indent = Value ; break ;
    case moWrapWidth :  Settings.WrapWidth = Value ; break ;
    case moMaxLines :   Settings.MaxLines = Value ; break ;
    case moRemember :
         Settings.RememberStates = Value != 0 ;
         if (Host != NULL && Host->Remember != NULL)
           *Host->Remember = Settings.RememberStates ;
         break ;
  }
  WriteSettings () ;
  return (true) ;
}

std::string MessageFontText (void)
{
  ReadSettings () ;
  return (FontText ()) ;
}

bool MessageFontIsOwn (void)
{
  ReadSettings () ;
  return (!Settings.FontName.empty () || Settings.FontSizeCenti > 0) ;
}

void MessageChooseFont (HWND Owner)
{
  CHOOSEFONT  cf ;
  LOGFONT     lf ;

  ReadSettings () ;
  int centi = Settings.FontSizeCenti > 0 ? Settings.FontSizeCenti : EditConfig.FontSizeCenti ;
  memset (&cf, 0, sizeof (cf)) ;
  memset (&lf, 0, sizeof (lf)) ;
  strncpy (lf.lfFaceName, Settings.FontName.empty () ? (LPCSTR) EditConfig.FontFace : Settings.FontName.c_str (), LF_FACESIZE - 1) ;
  lf.lfHeight = -MulDiv (centi > 0 ? centi : DEF_FONTSIZECENTI, DpiForWindowOrSystem (Owner), 7200) ;
  lf.lfWeight = FW_NORMAL ;
  lf.lfCharSet = DEFAULT_CHARSET ;
  cf.lStructSize = sizeof (cf) ;
  cf.hwndOwner = Owner ;
  cf.lpLogFont = &lf ;
  // the weight of each kind of line is set on the page, so the dialog offers no styles
  cf.Flags = CF_SCREENFONTS | CF_FIXEDPITCHONLY | CF_NOSTYLESEL | CF_INITTOLOGFONTSTRUCT ;
  if (!ChooseFont (&cf))
    return ;
  ReadSettings () ;
  Settings.FontName = lf.lfFaceName ;
  Settings.FontSizeCenti = cf.iPointSize * 10 ;
  WriteSettings () ;
}

void MessageUseEditorFont (void)
{
  ReadSettings () ;
  Settings.FontName.clear () ;
  Settings.FontSizeCenti = 0 ;
  WriteSettings () ;
}

// The page shows neither the zoom of the pane nor the colours of the parts of a line, which can only be set in the file: they stay.
void MessageRestoreDefaults (void)
{
  ReadSettings () ;
  const MessageSettings before = Settings ;

  MessageSettingsDefaults (&Settings) ;
  Settings.Zoom = before.Zoom ;
  for (int p = 0 ; p < mppCount ; p++)
  {
    Settings.PartSet [p] = before.PartSet [p] ;
    Settings.Parts [p] = before.Parts [p] ;
  }
  if (!MessageSettingsWrite (IniFile ().c_str (), &Settings))
    EditReportWriteFailure (IniFile ().c_str ()) ;
  if (Host != NULL)
  {
    for (int i = 0 ; i < Host->BlockCount ; i++)
      if (Host->Blocks [i].Value != NULL)
        *Host->Blocks [i].Value = Host->Blocks [i].Default ;
    if (Host->Remember != NULL)
      *Host->Remember = Settings.RememberStates ;
  }
  WriteBlocks () ;
  Changed () ;
}

INT_PTR CALLBACK MessageColoursProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int id = LOWORD (wParam) ;
  int code = HIWORD (wParam) ;
  int row, sel ;

  switch (message)
  {
    case WM_INITDIALOG :
         for (row = 0 ; row < RowCount ; row++)
         {
           std::string of = std::string (" of: ") + RowLabels [row] ;
           SetDlgItemText (hDlg, IDC_MSG_LABEL + row, RowLabels [row]) ;
           // (not to be seen: the box fills its control, and the sample is drawn. It is what a screen reader says.)
           SetDlgItemText (hDlg, IDC_MSG_OWN + row, ("Own color" + of).c_str ()) ;
           SetDlgItemText (hDlg, IDC_MSG_SWATCH + row, ("Color" + of).c_str ()) ;
           if (row != HeaderRow)
             SendDlgItemMessage (hDlg, IDC_MSG_WEIGHT + row, CB_ADDSTRING, 0, (LPARAM) FontsOwn) ;
           for (const char *name : WeightNames)
             SendDlgItemMessage (hDlg, IDC_MSG_WEIGHT + row, CB_ADDSTRING, 0, (LPARAM) name) ;
         }
         ShowLook (hDlg) ;
         return (FALSE) ;

    case WM_PARTREFRESH :
         if (LookShown != LookNow ())
           ShowLook (hDlg) ;
         return (TRUE) ;

    case WM_DRAWITEM :
         if (wParam < IDC_MSG_SWATCH || wParam >= IDC_MSG_SWATCH + RowCount)
           break ;
         DrawSwatch ((const DRAWITEMSTRUCT *) lParam) ;
         return (TRUE) ;

    case WM_COMMAND :
         if (Loading)
           break ;
         if (id >= IDC_MSG_OWN && id < IDC_MSG_OWN + RowCount && code == BN_CLICKED)
         {
           // ticked: the colour in use becomes the row's own, to be changed with the swatch
           row = id - IDC_MSG_OWN ;
           ReadSettings () ;
           SetRowColour (row, IsDlgButtonChecked (hDlg, id) == BST_CHECKED, RowColour (row)) ;
           WriteSettings () ;
           ShowLook (hDlg) ;
           return (TRUE) ;
         }
         if (id >= IDC_MSG_SWATCH && id < IDC_MSG_SWATCH + RowCount && code == BN_CLICKED)
         {
           ChooseRowColour (hDlg, id - IDC_MSG_SWATCH) ;
           return (TRUE) ;
         }
         if (id >= IDC_MSG_WEIGHT && id < IDC_MSG_WEIGHT + RowCount && code == CBN_SELCHANGE)
         {
           row = id - IDC_MSG_WEIGHT ;
           sel = (int) SendDlgItemMessage (hDlg, id, CB_GETCURSEL, 0, 0) ;
           ReadSettings () ;
           if (row == HeaderRow && sel >= 0 && sel < WeightCount)
             Settings.HeaderWeight = Weights [sel] ;
           else if (row != HeaderRow && sel >= 0 && sel <= WeightCount)
             Settings.Weights [row] = sel == 0 ? MessageWeightDefault : Weights [sel - 1] ;
           WriteSettings () ;
           ShowLook (hDlg) ;
           return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

INT_PTR CALLBACK MessageBlocksProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int i = LOWORD (wParam) - IDC_MSG_BLOCKFIRST ;

  switch (message)
  {
    case WM_INITDIALOG :
         CreateBlockSwitches (hDlg) ;
         ShowBlocks (hDlg) ;
         return (FALSE) ;

    case WM_PARTREFRESH :
         ShowBlocks (hDlg) ;
         return (TRUE) ;

    case WM_COMMAND :
         if (HIWORD (wParam) != BN_CLICKED || Host == NULL || i < 0 || i >= Host->BlockCount || Host->Blocks [i].Value == NULL)
           break ;
         *Host->Blocks [i].Value = IsDlgButtonChecked (hDlg, LOWORD (wParam)) == BST_CHECKED ;
         WriteBlocks () ;
         return (TRUE) ;
  }
  return (FALSE) ;
}
