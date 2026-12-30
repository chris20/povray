//******************************************************************************
///
/// @file windows/cmedit/msgoptions.cpp
///
/// The editor's side of the message pane: its settings (the Messages page of
/// the Options dialog, its look from the editor's colour scheme and font) and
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

// the rows of the colour table on the page: the kinds, then header lines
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

MessageSettings         Settings ;                  // what the page shows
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

void LoadMessagePage (HWND page)
{
  Loading = true ;
  MessageSettingsRead (IniFile ().c_str (), &Settings) ;
  if (Host != NULL && Host->Remember != NULL)
    Settings.RememberStates = *Host->Remember ;
  SetDlgItemText (page, IDC_MSG_FONTTEXT, FontText ().c_str ()) ;
  EnableWindow (GetDlgItem (page, IDC_MSG_EDITORFONT), !Settings.FontName.empty () || Settings.FontSizeCenti > 0) ;
  CheckDlgButton (page, IDC_MSG_WRAP, Settings.Wrap ? BST_CHECKED : BST_UNCHECKED) ;
  SetDlgItemInt (page, IDC_MSG_INDENT, Settings.Indent, FALSE) ;
  SetDlgItemInt (page, IDC_MSG_WRAPWIDTH, Settings.WrapWidth, FALSE) ;
  // the column means nothing while long lines do not wrap
  EnableWindow (GetDlgItem (page, IDC_MSG_WRAPWIDTH), Settings.Wrap) ;
  EnableWindow (GetDlgItem (page, IDC_MSG_WRAPLABEL), Settings.Wrap) ;
  SetDlgItemInt (page, IDC_MSG_MAXLINES, Settings.MaxLines, FALSE) ;
  for (int row = 0 ; row < RowCount ; row++)
  {
    CheckDlgButton (page, IDC_MSG_OWN + row, RowColourSet (row) ? BST_CHECKED : BST_UNCHECKED) ;
    InvalidateRect (GetDlgItem (page, IDC_MSG_SWATCH + row), NULL, TRUE) ;
    int sel = row == HeaderRow ? WeightIndex (Settings.HeaderWeight) :
              Settings.Weights [row] == MessageWeightDefault ? 0 : 1 + WeightIndex (Settings.Weights [row]) ;
    SendDlgItemMessage (page, IDC_MSG_WEIGHT + row, CB_SETCURSEL, sel, 0) ;
  }
  CheckDlgButton (page, IDC_MSG_REMEMBER, Settings.RememberStates ? BST_CHECKED : BST_UNCHECKED) ;
  for (int i = 0 ; Host != NULL && i < Host->BlockCount && IDC_MSG_BLOCKFIRST + i <= IDC_MSG_BLOCKLAST ; i++)
    if (Host->Blocks [i].Value != NULL)
      CheckDlgButton (page, IDC_MSG_BLOCKFIRST + i, *Host->Blocks [i].Value ? BST_CHECKED : BST_UNCHECKED) ;
  Loading = false ;
}

// the block switches, made from the host's description inside the Blocks group (below IDC_MSG_OPENLABEL), in the
// Tab order after it
void CreateBlockSwitches (HWND page)
{
  RECT        label ;
  HFONT       font = (HFONT) SendMessage (page, WM_GETFONT, 0, 0) ;
  HWND        after = GetDlgItem (page, IDC_MSG_OPENLABEL) ;
  const char  *group = NULL ;

  if (Host == NULL || after == NULL)
    return ;
  GetWindowRect (after, &label) ;
  MapWindowPoints (NULL, page, (POINT *) &label, 2) ;
  RECT unit = { 0, 0, 10, 11 } ;                    // indent and line pitch in dialog units
  MapDialogRect (page, &unit) ;
  RECT width = { 0, 0, 150, 10 } ;
  MapDialogRect (page, &width) ;
  int x = label.left ;
  int y = label.bottom + unit.bottom / 3 ;
  for (int i = 0 ; i < Host->BlockCount && IDC_MSG_BLOCKFIRST + i <= IDC_MSG_BLOCKLAST ; i++)
  {
    const MessageBlockSwitch &b = Host->Blocks [i] ;
    HWND w ;
    if (b.Group != NULL && (group == NULL || strcmp (group, b.Group) != 0))
    {
      w = CreateWindowEx (0, "STATIC", b.Group, WS_CHILD | WS_VISIBLE | SS_NOPREFIX, x, y + 1, width.right, width.bottom,
                          page, (HMENU) (INT_PTR) IDC_STATIC, hInstance, NULL) ;
      SendMessage (w, WM_SETFONT, (WPARAM) font, FALSE) ;
      SetWindowPos (w, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) ;
      after = w ;
      y += unit.bottom ;
    }
    group = b.Group ;
    int indent = b.Group != NULL ? unit.right : 0 ;
    w = CreateWindowEx (0, "BUTTON", b.Label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, x + indent, y,
                        width.right - indent, width.bottom, page, (HMENU) (INT_PTR) (IDC_MSG_BLOCKFIRST + i), hInstance, NULL) ;
    SendMessage (w, WM_SETFONT, (WPARAM) font, FALSE) ;
    SetWindowPos (w, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) ;
    after = w ;
    y += unit.bottom ;
  }
}

void ChooseMessageFont (HWND page)
{
  CHOOSEFONT  cf ;
  LOGFONT     lf ;
  int         centi = Settings.FontSizeCenti > 0 ? Settings.FontSizeCenti : EditConfig.FontSizeCenti ;

  memset (&cf, 0, sizeof (cf)) ;
  memset (&lf, 0, sizeof (lf)) ;
  strncpy (lf.lfFaceName, Settings.FontName.empty () ? (LPCSTR) EditConfig.FontFace : Settings.FontName.c_str (), LF_FACESIZE - 1) ;
  lf.lfHeight = -MulDiv (centi > 0 ? centi : DEF_FONTSIZECENTI, DpiForWindowOrSystem (page), 7200) ;
  lf.lfWeight = FW_NORMAL ;
  lf.lfCharSet = DEFAULT_CHARSET ;
  cf.lStructSize = sizeof (cf) ;
  cf.hwndOwner = GetAncestor (page, GA_ROOT) ;
  cf.lpLogFont = &lf ;
  // the weight of each kind of line is set on the page, so the dialog offers no styles
  cf.Flags = CF_SCREENFONTS | CF_FIXEDPITCHONLY | CF_NOSTYLESEL | CF_INITTOLOGFONTSTRUCT ;
  if (!ChooseFont (&cf))
    return ;
  Settings.FontName = lf.lfFaceName ;
  Settings.FontSizeCenti = cf.iPointSize * 10 ;
  WriteSettings () ;
  LoadMessagePage (page) ;
}

void ChooseRowColour (HWND page, int row)
{
  CHOOSECOLOR cc ;

  memset (&cc, 0, sizeof (cc)) ;
  cc.lStructSize = sizeof (cc) ;
  cc.hwndOwner = GetAncestor (page, GA_ROOT) ;
  cc.rgbResult = RowColour (row) ;
  cc.lpCustColors = CustomColours ;
  cc.Flags = CC_RGBINIT | CC_FULLOPEN ;
  if (!ChooseColor (&cc))
    return ;
  SetRowColour (row, true, cc.rgbResult) ;
  WriteSettings () ;
  LoadMessagePage (page) ;
}

// A number typed into a field is taken (written and applied) only when the typing is over: when the field loses the
// focus, Enter is pressed, the page is left or the dialog closes, or its spin control is clicked; never at each
// keystroke, which would apply every number on the way (typing 200000 passes through 2000). A value out of range is
// not taken: the field shows the value in use again.
void TakeNumber (HWND page, int id, int low, int high, int *value)
{
  BOOL        ok ;

  int v = (int) GetDlgItemInt (page, id, &ok, FALSE) ;
  if (ok && v >= low && v <= high)
  {
    if (v != *value)
    {
      *value = v ;
      WriteSettings () ;
    }
    return ;
  }
  Loading = true ;
  SetDlgItemInt (page, id, *value, FALSE) ;
  Loading = false ;
}

void TakeNumbers (HWND page)
{
  TakeNumber (page, IDC_MSG_INDENT, 0, MessagePaneMaxIndent, &Settings.Indent) ;
  TakeNumber (page, IDC_MSG_WRAPWIDTH, 0, MessagePaneMaxWrapWidth, &Settings.WrapWidth) ;
  TakeNumber (page, IDC_MSG_MAXLINES, MessagePaneMinMaxLines, MessagePaneMaxMaxLines, &Settings.MaxLines) ;
}

void WriteBlocks (void)
{
  if (Host != NULL && !MessageBlocksWrite (IniFile ().c_str (), Host->Blocks, Host->BlockCount))
    EditReportWriteFailure (IniFile ().c_str ()) ;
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

// The old message window's font, once: if it was not the old default, it becomes the pane's font
// whether the old font is still to be looked at (the host reads the old keys only then)
bool MessageOldFontPending (void)
{
  return (!MessageOldFontRead (IniFile ().c_str ())) ;
}

void CarryOverMessageFont (const char *Face, int SizeCenti, bool IsDefault)
{
  std::string ini = IniFile () ;

  if (MessageOldFontRead (ini.c_str ()))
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

// the pane's zoom changed (a key, the wheel with Ctrl, the settings applied): kept in [Messages] Zoom for the next run.
// Only that key is written: the pane's other settings stay as the user left them (a key not in the file is not written
// with its default).
void SaveMessagePaneZoom (int Zoom)
{
  MessageSettings s ;
  std::string     ini = IniFile () ;

  if (Zoom < MessagePaneMinZoom || Zoom > MessagePaneMaxZoom)
    return ;
  MessageSettingsRead (ini.c_str (), &s) ;
  if (s.Zoom == Zoom)
    return ;
  if (!MessageZoomWrite (ini.c_str (), Zoom))
    EditReportWriteFailure (ini.c_str ()) ;
  Settings.Zoom = Zoom ;                            // the page's copy, should it be open
}

int GetMessageMaxLines (void)
{
  MessageSettings s ;

  MessageSettingsRead (IniFile ().c_str (), &s) ;
  return (s.MaxLines) ;
}

// The pane's look from [Messages], the editor's font and its colour scheme
void GetMessageLook (MessagePaneStyle *Style)
{
  static std::string    font ;
  MessageSettings       s ;
  COLORREF              scheme [mpkCount] ;

  if (Style == NULL)
    return ;
  MessageSettingsRead (IniFile ().c_str (), &s) ;
  COLORREF back = SchemeBackground (scheme) ;
  MessageSettingsToStyle (&s, EditConfig.FontFace, EditConfig.FontSizeCenti, EditConfig.FontWeight, back, scheme, Style, &font) ;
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
// the Messages page of the Options dialog

void MessagePageRestore (void)
{
  MessageSettingsDefaults (&Settings) ;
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

void MessagePageLoad (HWND Page)
{
  LoadMessagePage (Page) ;
}

// Enter pressed, the page left or the dialog closing: the numbers typed are taken
void MessagePageTakeNumbers (HWND Page)
{
  if (Page != NULL && !Loading)
    TakeNumbers (Page) ;
}

INT_PTR CALLBACK MessagePageProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         SetWindowLongPtr (hDlg, GWLP_USERDATA, lParam) ;
         for (int row = 0 ; row < RowCount ; row++)
         {
           SetDlgItemText (hDlg, IDC_MSG_LABEL + row, RowLabels [row]) ;
           if (row != HeaderRow)
             SendDlgItemMessage (hDlg, IDC_MSG_WEIGHT + row, CB_ADDSTRING, 0, (LPARAM) FontsOwn) ;
           for (int i = 0 ; i < WeightCount ; i++)
             SendDlgItemMessage (hDlg, IDC_MSG_WEIGHT + row, CB_ADDSTRING, 0, (LPARAM) WeightNames [i]) ;
         }
         SendDlgItemMessage (hDlg, IDC_MSG_INDENTSPIN, UDM_SETRANGE32, 0, MessagePaneMaxIndent) ;
         SendDlgItemMessage (hDlg, IDC_MSG_INDENT, EM_SETLIMITTEXT, 1, 0) ;
         SendDlgItemMessage (hDlg, IDC_MSG_WRAPWIDTH, EM_SETLIMITTEXT, 4, 0) ;
         SendDlgItemMessage (hDlg, IDC_MSG_MAXLINES, EM_SETLIMITTEXT, 7, 0) ;
         CreateBlockSwitches (hDlg) ;
         LoadMessagePage (hDlg) ;
         return (FALSE) ;

    case WM_VSCROLL :
         // a click on the indent's spin control: the number it put in the field is taken at once
         if ((HWND) lParam == GetDlgItem (hDlg, IDC_MSG_INDENTSPIN) && !Loading)
         {
           TakeNumber (hDlg, IDC_MSG_INDENT, 0, MessagePaneMaxIndent, &Settings.Indent) ;
           return (TRUE) ;
         }
         break ;

    case WM_DRAWITEM :
         if (wParam >= IDC_MSG_SWATCH && wParam < IDC_MSG_SWATCH + RowCount)
         {
           DrawSwatch ((const DRAWITEMSTRUCT *) lParam) ;
           return (TRUE) ;
         }
         break ;

    case WM_COMMAND :
         {
           int id = LOWORD (wParam) ;
           int code = HIWORD (wParam) ;
           if (Loading)
             break ;
           if (id >= IDC_MSG_OWN && id < IDC_MSG_OWN + RowCount && code == BN_CLICKED)
           {
             // ticked: the colour in use becomes the row's own, to be changed with the swatch
             int row = id - IDC_MSG_OWN ;
             SetRowColour (row, IsDlgButtonChecked (hDlg, id) == BST_CHECKED, RowColour (row)) ;
             WriteSettings () ;
             LoadMessagePage (hDlg) ;
             return (TRUE) ;
           }
           if (id >= IDC_MSG_SWATCH && id < IDC_MSG_SWATCH + RowCount && code == BN_CLICKED)
           {
             ChooseRowColour (hDlg, id - IDC_MSG_SWATCH) ;
             return (TRUE) ;
           }
           if (id >= IDC_MSG_WEIGHT && id < IDC_MSG_WEIGHT + RowCount && code == CBN_SELCHANGE)
           {
             int row = id - IDC_MSG_WEIGHT ;
             int sel = (int) SendDlgItemMessage (hDlg, id, CB_GETCURSEL, 0, 0) ;
             if (row == HeaderRow ? sel >= 0 && sel < WeightCount : sel >= 0 && sel <= WeightCount)
             {
               if (row == HeaderRow)
                 Settings.HeaderWeight = Weights [sel] ;
               else
                 Settings.Weights [row] = sel == 0 ? MessageWeightDefault : Weights [sel - 1] ;
               WriteSettings () ;
               LoadMessagePage (hDlg) ;
             }
             return (TRUE) ;
           }
           if (id >= IDC_MSG_BLOCKFIRST && id <= IDC_MSG_BLOCKLAST && code == BN_CLICKED)
           {
             int i = id - IDC_MSG_BLOCKFIRST ;
             if (Host != NULL && i < Host->BlockCount && Host->Blocks [i].Value != NULL)
             {
               *Host->Blocks [i].Value = IsDlgButtonChecked (hDlg, id) == BST_CHECKED ;
               WriteBlocks () ;
             }
             return (TRUE) ;
           }
           switch (id)
           {
             case IDC_MSG_FONT :
                  ChooseMessageFont (hDlg) ;
                  return (TRUE) ;

             case IDC_MSG_EDITORFONT :
                  Settings.FontName.clear () ;
                  Settings.FontSizeCenti = 0 ;
                  WriteSettings () ;
                  LoadMessagePage (hDlg) ;
                  return (TRUE) ;

             case IDC_MSG_WRAP :
                  Settings.Wrap = IsDlgButtonChecked (hDlg, id) == BST_CHECKED ;
                  WriteSettings () ;
                  EnableWindow (GetDlgItem (hDlg, IDC_MSG_WRAPWIDTH), Settings.Wrap) ;
                  EnableWindow (GetDlgItem (hDlg, IDC_MSG_WRAPLABEL), Settings.Wrap) ;
                  return (TRUE) ;

             case IDC_MSG_WRAPWIDTH :
                  if (code == EN_KILLFOCUS)
                    TakeNumber (hDlg, id, 0, MessagePaneMaxWrapWidth, &Settings.WrapWidth) ;
                  return (TRUE) ;

             case IDC_MSG_INDENT :
                  if (code == EN_KILLFOCUS)
                    TakeNumber (hDlg, id, 0, MessagePaneMaxIndent, &Settings.Indent) ;
                  return (TRUE) ;

             case IDC_MSG_MAXLINES :
                  if (code == EN_KILLFOCUS)
                    TakeNumber (hDlg, id, MessagePaneMinMaxLines, MessagePaneMaxMaxLines, &Settings.MaxLines) ;
                  return (TRUE) ;

             case IDC_MSG_REMEMBER :
                  Settings.RememberStates = IsDlgButtonChecked (hDlg, id) == BST_CHECKED ;
                  if (Host != NULL && Host->Remember != NULL)
                    *Host->Remember = Settings.RememberStates ;
                  WriteSettings () ;
                  return (TRUE) ;
           }
         }
         break ;
  }
  return (FALSE) ;
}
