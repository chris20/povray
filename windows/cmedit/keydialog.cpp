//******************************************************************************
///
/// @file windows/cmedit/keydialog.cpp
///
/// The Key Bindings dialog (Editor > Key Bindings) and its key-capture field.
/// PROTOTYPE, round 3 (23 Nov 2026).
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
#include "cscintilla_res.h"
#include "keymap.h"
#include "editorinterface.h"
#include "..\pvedit.h"
#include "options.h"

#include <string>
#include <vector>
#include <algorithm>

// Learned from (no code taken): Programmer's Notepad 2 (a list of commands, the keys of the selected one in a small list
// with Remove, a capture field and a live "currently used by" line), Notepad++'s Shortcut Mapper (the filter box that
// matches words against name and key; refusing bare printable keys), Geany (the "move it?" question when a key is in use).
// The standard hot key control (msctls_hotkey32) cannot be used: it gives Enter, Tab, Space, Delete, Escape and
// Backspace to DefWindowProc, and POV-Ray's defaults use all of them.

extern HWND             hMainWindow ;
extern HINSTANCE        hInstance ;

//------------------------------------------------------------------------------------------------------------------------
// the capture field's logic: the subclass below feeds it every keyboard message

LRESULT CaptureKeyMessage (CaptureState *s, UINT Message, WPARAM wParam, LPARAM lParam)
{
  switch (Message)
  {
    case WM_GETDLGCODE :
         return (DLGC_WANTALLKEYS) ;                // Tab, Enter and Escape come here, not to the dialog manager

    case WM_KEYDOWN :
    case WM_SYSKEYDOWN :
         if (IsModifierKey ((UINT) wParam) || wParam == VK_PROCESSKEY)
           return (0) ;                             // a modifier alone is not a key
         s->Mods = 0 ;
         if (GetKeyState (VK_CONTROL) < 0)
           s->Mods |= HOTKEYF_CONTROL ;
         if (GetKeyState (VK_SHIFT) < 0)
           s->Mods |= HOTKEYF_SHIFT ;
         if (GetKeyState (VK_MENU) < 0)
           s->Mods |= HOTKEYF_ALT ;
         s->Vk = (UINT) wParam ;
         s->Have = true ;
         return (1) ;
  }
  return (0) ;                                      // WM_CHAR, WM_SYSCHAR, WM_KEYUP ...: swallowed by the caller
}

//------------------------------------------------------------------------------------------------------------------------
// the dialog's logic, on a copy of the key map (reachable from the harness)

static std::string Lower (std::string s)
{
  for (size_t i = 0 ; i < s.size () ; i++)
    s [i] = (char) tolower ((unsigned char) s [i]) ;
  return (s) ;
}

typedef struct
{
  int         Row ;
  int         Category ;
  std::string Label ;
} SortRow ;

static bool RowLess (const SortRow &a, const SortRow &b)
{
  if (a.Category != b.Category)
    return (a.Category < b.Category) ;
  return (_stricmp (a.Label.c_str (), b.Label.c_str ()) < 0) ;
}

std::vector<int> KeyDialogRows (const KeyMapVector &Map, const char *Filter)
{
  std::vector<std::string> tokens ;
  std::vector<SortRow>     rows ;
  std::string              f = Lower (Filter != NULL ? Filter : "") ;

  for (size_t start = 0 ; start < f.size () ; )
  {
    size_t end = f.find (' ', start) ;
    if (end == std::string::npos)
      end = f.size () ;
    if (end > start)
      tokens.push_back (f.substr (start, end - start)) ;
    start = end + 1 ;
  }
  for (int r = 0 ; r < EditCommandCount ; r++)
  {
    SortRow     row ;
    const EditCommand &c = EditCommands [r] ;
    row.Row = r ;
    row.Category = c.Category ;
    row.Label = c.Label ;
    std::string text = std::string (EditCategoryNames [c.Category]) + "\n" + c.Label + "\n" + c.Name + "\n" + KeysForCommand (Map, r) ;
    text = Lower (text) ;
    bool match = true ;
    for (size_t t = 0 ; t < tokens.size () && match ; t++)
      match = text.find (tokens [t]) != std::string::npos ;
    if (match)
      rows.push_back (row) ;
  }
  std::stable_sort (rows.begin (), rows.end (), RowLess) ;
  std::vector<int> result ;
  for (size_t i = 0 ; i < rows.size () ; i++)
    result.push_back (rows [i].Row) ;
  return (result) ;
}

std::string KeyDialogStatus (const KeyMapVector &Map, int Command, const CaptureState &c)
{
  if (!c.Have)
    return ("Press the new key in the field above; click another control to leave it.") ;
  std::string key = KeyToString (c.Mods, c.Vk) ;
  int sk = FindSystemKey (c.Mods, c.Vk) ;
  if (sk >= 0)
    return ("Not allowed: " + key + " belongs to Windows (" + SystemKeys [sk].Text + ")") ;
  int v = KeyValidity (c.Mods, c.Vk) ;
  if (v == kvPrintable)
    return ("Not allowed: " + key + " types a character") ;
  if (MainWindowPlainKey (Command, c.Mods, c.Vk))
    return ("Not allowed for a main-window command: " + key + " has neither Ctrl nor Alt, and the main window would take it from the editor, the message pane and the toolbar's fields") ;
  std::string s ;
  int at = FindKey (Map, c.Mods, c.Vk) ;
  if (at < 0)
    s = key + ": not used" ;
  else if (Map [at].Command == Command)
    s = key + ": already a key of this command" ;
  else
    s = key + ": used by " + EditCommands [Map [at].Command].Label ;
  if (v == kvAltGr)
    s += ". Warning: Ctrl+Alt is AltGr on some keyboards" ;
  std::string menu = MenuForMnemonic (c.Mods, c.Vk) ;
  if (menu != "")
    s += ". Warning: it opens the " + menu + " menu" ;
  return (s) ;
}

int KeyDialogAssign (KeyMapVector &Map, int Command, BYTE Mods, UINT Vk, bool Move, bool TakeMenuKey)
{
  KeyBinding  b ;

  if (Command < 0 || Command >= EditCommandCount || Vk == 0)
    return (kaNothing) ;
  switch (KeyValidity (Mods, Vk))
  {
    case kvSystem :    return (kaRefusedSystem) ;
    case kvPrintable : return (kaRefusedPrintable) ;
  }
  if (MainWindowPlainKey (Command, Mods, Vk))
    return (kaRefusedPlain) ;
  int at = FindKey (Map, Mods, Vk) ;
  if (!TakeMenuKey && MenuForMnemonic (Mods, Vk) != "" && (at < 0 || Map [at].Command != Command))
    return (kaNeedsMenuKeyConfirm) ;
  if (at >= 0)
  {
    if (Map [at].Command == Command)
      return (kaAlready) ;
    if (!Move)
      return (kaNeedsMove) ;
    Map.erase (Map.begin () + at) ;
  }
  b.Mods = Mods ;
  b.Vk = Vk ;
  b.Command = Command ;
  Map.push_back (b) ;
  return (kaAdded) ;
}

void KeyDialogRemove (KeyMapVector &Map, int Command, BYTE Mods, UINT Vk)
{
  int at = FindKey (Map, Mods, Vk) ;

  if (at >= 0 && Map [at].Command == Command)
    Map.erase (Map.begin () + at) ;
}

// back to the command's default keys; a default key that another command has now is left with it
void KeyDialogResetCommand (KeyMapVector &Map, int Command)
{
  for (size_t i = Map.size () ; i-- > 0 ; )
    if (Map [i].Command == Command)
      Map.erase (Map.begin () + i) ;
  for (size_t i = 0 ; i < DefaultKeys.size () ; i++)
    if (DefaultKeys [i].Command == Command && FindKey (Map, DefaultKeys [i].Mods, DefaultKeys [i].Vk) < 0)
      Map.push_back (DefaultKeys [i]) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the dialog: since round 4 (coder E) the Keyboard page of the Options dialog (options.cpp). A change is saved in
// pvedit-keys.ini and applied to every editor at once; there is no OK or Cancel any more.
//
// The capture field (round 3 swallowed every key, Tab and Escape included, so a keyboard user could not leave it): it
// takes keys only while armed, by the Press New Key button or F2 in the command list. It takes one key; it lets go of
// the keyboard when that key is released (so the key's own character does not reach the dialog) and the focus moves to
// Assign. Clicking elsewhere disarms it too.

typedef struct
{
  HWND          hDlg ;
  KeyMapVector  Keys ;              // ActiveKeys as last saved; every edit is made on it, saved and read back
  int           Command ;           // selected command, -1 for none or a main-window row
  CaptureState  Capture ;
  WNDPROC       OldCaptureProc ;
  bool          Armed ;             // the capture field takes the next key
  UINT          HeldVk ;            // the key just taken: the field keeps the keyboard until it is released
} KeyDialogData ;

static KeyDialogData *Dlg ;

static void SetStatus (void)
{
  std::string s ;

  if (Dlg->Armed && !Dlg->Capture.Have)
    s = "Press the key now (any key, Tab and Escape included, is taken)." ;
  else if (!Dlg->Capture.Have)
    s = "Press New Key (or F2 in the list), then the key; Assign gives it to the selected command." ;
  else
    s = KeyDialogStatus (Dlg->Keys, Dlg->Command, Dlg->Capture) ;
  SetDlgItemText (Dlg->hDlg, IDC_KEYS_STATUS, s.c_str ()) ;
}

static std::string RowLabel (int Row)
{
  std::string s = EditCommands [Row].Label ;
  if (!SameKeys (Dlg->Keys, DefaultKeys, Row))
    s += " *" ;                                     // changed from the key set's default
  return (s) ;
}

static std::string RowKeys (int Row)
{
  return (KeysForCommand (Dlg->Keys, Row)) ;
}

static void FillCurrent (void)
{
  HWND        list = GetDlgItem (Dlg->hDlg, IDC_KEYS_CURRENT) ;
  std::string str ;

  SendMessage (list, LB_RESETCONTENT, 0, 0) ;
  for (size_t i = 0 ; Dlg->Command >= 0 && i < Dlg->Keys.size () ; i++)
  {
    if (Dlg->Keys [i].Command != Dlg->Command)
      continue ;
    int item = (int) SendMessage (list, LB_ADDSTRING, 0, (LPARAM) KeyToString (Dlg->Keys [i].Mods, Dlg->Keys [i].Vk).c_str ()) ;
    SendMessage (list, LB_SETITEMDATA, item, MAKELONG (Dlg->Keys [i].Vk, Dlg->Keys [i].Mods)) ;
  }
  SendMessage (list, LB_SETCURSEL, 0, 0) ;
  bool editable = Dlg->Command >= 0 ;
  EnableWindow (GetDlgItem (Dlg->hDlg, IDC_KEYS_REMOVE), editable && SendMessage (list, LB_GETCOUNT, 0, 0) > 0) ;
  EnableWindow (GetDlgItem (Dlg->hDlg, IDC_KEYS_RESETONE), editable) ;
  EnableWindow (GetDlgItem (Dlg->hDlg, IDC_KEYS_ASSIGN), editable) ;
  EnableWindow (GetDlgItem (Dlg->hDlg, IDC_KEYS_SETKEY), editable) ;
  if (Dlg->Command >= 0 && (EditCommands [Dlg->Command].Sci == SCI_TAB || EditCommands [Dlg->Command].Sci == SCI_BACKTAB ||
                            EditCommands [Dlg->Command].Post == ID_KEYWORDEXPAND || EditCommands [Dlg->Command].Post == ID_KEYWORDEXPANDBACK))
    str = std::string ("Name in pvedit-keys.ini: ") + EditCommands [Dlg->Command].Name + ". Keyword expansion follows the Tab key itself, ahead of any binding." ;
  else if (IsMainWindowCommand (Dlg->Command))
    str = std::string ("Name in pvedit-keys.ini: ") + EditCommands [Dlg->Command].Name + ". A main-window key: it acts everywhere but in dialogs." ;
  else if (Dlg->Command >= 0)
    str = std::string ("Command name in pvedit-keys.ini: ") + EditCommands [Dlg->Command].Name ;
  SetDlgItemText (Dlg->hDlg, IDC_KEYS_HELP, str.c_str ()) ;
}

static void UpdateRow (int Row)
{
  HWND        lv = GetDlgItem (Dlg->hDlg, IDC_KEYS_LIST) ;
  LVFINDINFO  fi ;

  fi.flags = LVFI_PARAM ;
  fi.lParam = Row ;
  int item = ListView_FindItem (lv, -1, &fi) ;
  if (item < 0)
    return ;
  std::string label = RowLabel (Row) ;
  std::string keys = RowKeys (Row) ;
  ListView_SetItemText (lv, item, 1, (LPSTR) label.c_str ()) ;
  ListView_SetItemText (lv, item, 2, (LPSTR) keys.c_str ()) ;
}

static void UpdateAllRows (void)
{
  for (int r = 0 ; r < EditCommandCount ; r++)
    UpdateRow (r) ;
}

static void FillList (void)
{
  HWND        lv = GetDlgItem (Dlg->hDlg, IDC_KEYS_LIST) ;
  char        filter [256] ;
  int         select = 0 ;

  GetDlgItemText (Dlg->hDlg, IDC_KEYS_FILTER, filter, sizeof (filter)) ;
  std::vector<int> rows = KeyDialogRows (Dlg->Keys, filter) ;
  SendMessage (lv, WM_SETREDRAW, FALSE, 0) ;
  ListView_DeleteAllItems (lv) ;
  for (size_t i = 0 ; i < rows.size () ; i++)
  {
    std::string category = EditCategoryNames [EditCommands [rows [i]].Category] ;
    std::string label = RowLabel (rows [i]) ;
    std::string keys = RowKeys (rows [i]) ;
    LVITEM item ;
    memset (&item, 0, sizeof (item)) ;
    item.mask = LVIF_TEXT | LVIF_PARAM ;
    item.iItem = (int) i ;
    item.pszText = (LPSTR) category.c_str () ;
    item.lParam = rows [i] ;
    int at = ListView_InsertItem (lv, &item) ;
    ListView_SetItemText (lv, at, 1, (LPSTR) label.c_str ()) ;
    ListView_SetItemText (lv, at, 2, (LPSTR) keys.c_str ()) ;
    if (rows [i] == Dlg->Command)
      select = (int) i ;
  }
  SendMessage (lv, WM_SETREDRAW, TRUE, 0) ;
  if (rows.empty ())
  {
    Dlg->Command = -1 ;
    FillCurrent () ;
    SetStatus () ;
  }
  else
  {
    ListView_SetItemState (lv, select, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED) ;
    ListView_EnsureVisible (lv, select, FALSE) ;
  }
}

static void ShowProblems (void)
{
  std::string s ;

  for (size_t i = 0 ; i < KeymapProblems.size () && i < 2 ; i++)
    s += (i ? "\r\n" : "") + KeymapProblems [i] ;
  if (KeymapProblems.size () > 2)
    s += " (and " + std::to_string (KeymapProblems.size () - 2) + " more)" ;
  SetDlgItemText (Dlg->hDlg, IDC_KEYS_PROBLEMS, s.c_str ()) ;
  ShowWindow (GetDlgItem (Dlg->hDlg, IDC_KEYS_PROBLEMS), KeymapProblems.empty () ? SW_HIDE : SW_SHOW) ;
}

// the edited map goes to pvedit-keys.ini and back: the file is the truth, and every editor gets it at once
static bool Commit (void)
{
  bool ok = KeymapSave (Dlg->Keys) ;                // a failure is reported by KeymapSave (status bar, message window)
  KeymapLoad () ;
  KeymapApply () ;
  if (ok)
    Dlg->Keys = ActiveKeys ;
  else
    SetDlgItemText (Dlg->hDlg, IDC_KEYS_STATUS, ("Not saved: " + KeysFileName () + " cannot be written; the change lasts until POV-Ray closes").c_str ()) ;
  ShowProblems () ;
  return (ok) ;
}

static void Arm (bool On)
{
  HWND capture = GetDlgItem (Dlg->hDlg, IDC_KEYS_CAPTURE) ;

  Dlg->Armed = On ;
  Dlg->HeldVk = 0 ;
  if (On)
  {
    Dlg->Capture.Have = false ;
    SetWindowText (capture, "(press a key)") ;
    SetFocus (capture) ;
  }
  else if (!Dlg->Capture.Have)
    SetWindowText (capture, "") ;
  SetStatus () ;
}

// Round 4 review fix: the dialog manager (IsDialogMessage) translates a key before this window gets it, so the key's
// WM_CHAR or WM_SYSCHAR is already waiting in the queue, and IsDialogMessage acts on a WM_SYSCHAR as one of the
// dialog's mnemonics whatever WM_GETDLGCODE says (seen in the GUI: Alt+L pressed C&lear, Alt+N Press &New Key, Alt+E
// &Edit File, which closed the dialog). A key the field takes leaves nothing behind.
static void DropPendingChars (HWND hWnd)
{
  MSG m ;

  while (PeekMessage (&m, hWnd, WM_CHAR, WM_DEADCHAR, PM_REMOVE)) ;
  while (PeekMessage (&m, hWnd, WM_SYSCHAR, WM_SYSDEADCHAR, PM_REMOVE)) ;
}

static LRESULT CALLBACK CaptureProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_GETDLGCODE :
         if (Dlg->Armed || Dlg->HeldVk != 0)
           return (CaptureKeyMessage (&Dlg->Capture, message, wParam, lParam)) ;
         break ;                                    // not armed: an ordinary read-only field, Tab moves on

    case WM_KEYDOWN :
    case WM_SYSKEYDOWN :
         if (!Dlg->Armed)
         {
           if (Dlg->HeldVk == 0)
             break ;
           DropPendingChars (hWnd) ;                // the held key repeating, or another key while it is held
           return (0) ;
         }
         if (CaptureKeyMessage (&Dlg->Capture, message, wParam, lParam))
         {
           SetWindowText (hWnd, KeyToString (Dlg->Capture.Mods, Dlg->Capture.Vk).c_str ()) ;
           Dlg->Armed = false ;
           Dlg->HeldVk = (UINT) wParam ;            // keep the keyboard until this key is released
           SetStatus () ;
         }
         DropPendingChars (hWnd) ;
         return (0) ;

    case WM_KEYUP :
    case WM_SYSKEYUP :
         if (Dlg->HeldVk != 0 && (UINT) wParam == Dlg->HeldVk)
         {
           Dlg->HeldVk = 0 ;
           SetFocus (GetDlgItem (Dlg->hDlg, IDC_KEYS_ASSIGN)) ;
           return (0) ;
         }
         if (Dlg->Armed || Dlg->HeldVk != 0)
           return (0) ;
         break ;

    case WM_CHAR :
    case WM_SYSCHAR :
    case WM_DEADCHAR :
    case WM_SYSDEADCHAR :
         if (Dlg->Armed || Dlg->HeldVk != 0)
           return (0) ;                             // nothing reaches the edit control or DefWindowProc (Alt+F4, Alt+Space)
         break ;

    case WM_KILLFOCUS :
         if (Dlg->Armed)
           Arm (false) ;
         Dlg->HeldVk = 0 ;
         break ;
  }
  return (CallWindowProc (Dlg->OldCaptureProc, hWnd, message, wParam, lParam)) ;
}

static void Assign (void)
{
  if (Dlg->Command < 0 || !Dlg->Capture.Have)
  {
    MessageBeep (MB_ICONEXCLAMATION) ;
    return ;
  }
  HWND owner = GetAncestor (Dlg->hDlg, GA_ROOT) ;
  bool takeMenuKey = false ;
  int result = KeyDialogAssign (Dlg->Keys, Dlg->Command, Dlg->Capture.Mods, Dlg->Capture.Vk, false) ;
  if (result == kaNeedsMenuKeyConfirm)
  {
    // round 4 (coder D): Alt + a menu-bar letter may be bound, but the user is told what it takes over first
    std::string key = KeyToString (Dlg->Capture.Mods, Dlg->Capture.Vk) ;
    std::string menu = MenuForMnemonic (Dlg->Capture.Mods, Dlg->Capture.Vk) ;
    std::string q = key + " opens the " + menu + " menu.\n\nIf you bind it, " + key + " runs '" + EditCommands [Dlg->Command].Label +
                    "' while you type in the editor, and the " + menu + " menu no longer opens with it there. The menu "
                    "still opens with the mouse, or by pressing and releasing Alt and then the letter.\n\nTake " + key +
                    " from the " + menu + " menu?" ;
    if (MessageBox (owner, q.c_str (), "Key Bindings", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
      return ;
    takeMenuKey = true ;
    result = KeyDialogAssign (Dlg->Keys, Dlg->Command, Dlg->Capture.Mods, Dlg->Capture.Vk, false, true) ;
  }
  int other = -1 ;
  if (result == kaNeedsMove)
  {
    other = Dlg->Keys [FindKey (Dlg->Keys, Dlg->Capture.Mods, Dlg->Capture.Vk)].Command ;
    std::string q = KeyToString (Dlg->Capture.Mods, Dlg->Capture.Vk) + " is used by '" + EditCommands [other].Label +
                    "'.\n\nMove it to '" + EditCommands [Dlg->Command].Label + "'?" ;
    if (MessageBox (owner, q.c_str (), "Key Bindings", MB_YESNO | MB_ICONQUESTION) != IDYES)
      return ;
    result = KeyDialogAssign (Dlg->Keys, Dlg->Command, Dlg->Capture.Mods, Dlg->Capture.Vk, true, takeMenuKey) ;
  }
  if (result != kaAdded)
  {
    MessageBeep (MB_ICONEXCLAMATION) ;              // the status line already says why
    return ;
  }
  Commit () ;
  if (other >= 0)
    UpdateRow (other) ;
  UpdateRow (Dlg->Command) ;
  FillCurrent () ;
  SetStatus () ;
}

// the Key set list: the user's own changes are kept on the new set or removed, as the user says
static void ChangeSet (void)
{
  HWND combo = GetDlgItem (Dlg->hDlg, IDC_KEYS_SET) ;
  int  set = (int) SendMessage (combo, CB_GETCURSEL, 0, 0) ;
  bool keep = false ;

  if (set < 0 || set >= ksCount || set == KeySetActive)
    return ;
  int own = KeymapOwnChanges () ;
  if (own > 0)
  {
    std::string q = "You have changed the keys of " + std::to_string (own) + (own == 1 ? " command" : " commands") + " from those of the " +
                    KeySetNames [KeySetActive].Label + " key set.\n\nKeep your changes on top of the " + KeySetNames [set].Label +
                    " key set?\n\nYes: your changes stay. No: they are removed, and every key is the " + KeySetNames [set].Label + " set's." ;
    int answer = MessageBox (GetAncestor (Dlg->hDlg, GA_ROOT), q.c_str (), "Key Set", MB_YESNOCANCEL | MB_ICONQUESTION) ;
    if (answer == IDCANCEL)
    {
      SendMessage (combo, CB_SETCURSEL, KeySetActive, 0) ;
      return ;
    }
    keep = answer == IDYES ;
  }
  KeymapChangeSet (set, keep) ;
  Dlg->Keys = ActiveKeys ;
  SendMessage (combo, CB_SETCURSEL, KeySetActive, 0) ;
  FillList () ;
  FillCurrent () ;
  ShowProblems () ;
  SetStatus () ;
}

void KeyPageRestoreDefaults (void)
{
  if (Dlg == NULL)
  {
    KeymapSave (DefaultKeys) ;
    KeymapLoad () ;
    KeymapApply () ;
    return ;
  }
  Dlg->Keys = DefaultKeys ;
  Commit () ;
  UpdateAllRows () ;
  FillCurrent () ;
  SetStatus () ;
}

void KeyPageSelectCommand (int Command)
{
  if (Dlg == NULL || Command < 0 || Command >= EditCommandCount)
    return ;
  Dlg->Command = Command ;
  SetDlgItemText (Dlg->hDlg, IDC_KEYS_FILTER, EditCommands [Command].Name) ;   // EN_CHANGE refills the list
  FillList () ;
  FillCurrent () ;
  SetStatus () ;
  SetFocus (GetDlgItem (Dlg->hDlg, IDC_KEYS_SETKEY)) ;
}

INT_PTR CALLBACK KeyPageProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         {
           Dlg = new KeyDialogData ;
           Dlg->hDlg = hDlg ;
           Dlg->Keys = ActiveKeys ;
           Dlg->Command = FindCommandByName ("Find") ;
           Dlg->Capture.Mods = 0 ;
           Dlg->Capture.Vk = 0 ;
           Dlg->Capture.Have = false ;
           Dlg->Armed = false ;
           Dlg->HeldVk = 0 ;
           HWND lv = GetDlgItem (hDlg, IDC_KEYS_LIST) ;
           ListView_SetExtendedListViewStyle (lv, LVS_EX_FULLROWSELECT) ;
           RECT r ;
           GetClientRect (lv, &r) ;
           int w = r.right - GetSystemMetrics (SM_CXVSCROLL) ;
           LVCOLUMN col ;
           memset (&col, 0, sizeof (col)) ;
           col.mask = LVCF_TEXT | LVCF_WIDTH ;
           col.pszText = (LPSTR) "Category" ;
           col.cx = w * 18 / 100 ;
           ListView_InsertColumn (lv, 0, &col) ;
           col.pszText = (LPSTR) "Command" ;
           col.cx = w * 50 / 100 ;
           ListView_InsertColumn (lv, 1, &col) ;
           col.pszText = (LPSTR) "Keys" ;
           col.cx = w - w * 18 / 100 - w * 50 / 100 ;
           ListView_InsertColumn (lv, 2, &col) ;
           Dlg->OldCaptureProc = (WNDPROC) SetWindowLongPtr (GetDlgItem (hDlg, IDC_KEYS_CAPTURE), GWLP_WNDPROC, (LONG_PTR) CaptureProc) ;
           HWND combo = GetDlgItem (hDlg, IDC_KEYS_SET) ;
           for (int i = 0 ; i < ksCount ; i++)
             SendMessage (combo, CB_ADDSTRING, 0, (LPARAM) KeySetNames [i].Label) ;
           SendMessage (combo, CB_SETCURSEL, KeySetActive, 0) ;
           FillList () ;
           ShowProblems () ;
           SetStatus () ;
         }
         return (FALSE) ;

    case WM_DESTROY :
         if (Dlg != NULL && Dlg->hDlg == hDlg)
         {
           SetWindowLongPtr (GetDlgItem (hDlg, IDC_KEYS_CAPTURE), GWLP_WNDPROC, (LONG_PTR) Dlg->OldCaptureProc) ;
           delete Dlg ;
           Dlg = NULL ;
         }
         break ;

    case WM_NOTIFY :
         {
           NMHDR *nm = (NMHDR *) lParam ;
           if (nm->idFrom != IDC_KEYS_LIST || Dlg == NULL)
             break ;
           if (nm->code == LVN_ITEMCHANGED)
           {
             NMLISTVIEW *lv = (NMLISTVIEW *) lParam ;
             if ((lv->uNewState & LVIS_SELECTED) != 0 && (lv->uOldState & LVIS_SELECTED) == 0)
             {
               Dlg->Command = (int) lv->lParam >= 0 ? (int) lv->lParam : -1 ;
               FillCurrent () ;
               SetStatus () ;
             }
             return (TRUE) ;
           }
           if (nm->code == LVN_KEYDOWN && ((NMLVKEYDOWN *) lParam)->wVKey == VK_F2 && Dlg->Command >= 0)
           {
             Arm (true) ;
             return (TRUE) ;
           }
         }
         break ;

    case WM_COMMAND :
         if (Dlg == NULL)
           break ;
         switch (LOWORD (wParam))
         {
           case IDC_KEYS_FILTER :
                if (HIWORD (wParam) == EN_CHANGE)
                  FillList () ;
                return (TRUE) ;

           case IDC_KEYS_SET :
                if (HIWORD (wParam) == CBN_SELCHANGE)
                  ChangeSet () ;
                return (TRUE) ;

           case IDC_KEYS_SETKEY :
                Arm (true) ;
                return (TRUE) ;

           case IDC_KEYS_ASSIGN :
                Assign () ;
                return (TRUE) ;

           case IDC_KEYS_CLEAR :
                Dlg->Capture.Have = false ;
                Arm (false) ;
                SetDlgItemText (hDlg, IDC_KEYS_CAPTURE, "") ;
                SetStatus () ;
                return (TRUE) ;

           case IDC_KEYS_REMOVE :
                {
                  HWND list = GetDlgItem (hDlg, IDC_KEYS_CURRENT) ;
                  int item = (int) SendMessage (list, LB_GETCURSEL, 0, 0) ;
                  if (item < 0 || Dlg->Command < 0)
                    return (TRUE) ;
                  LPARAM data = SendMessage (list, LB_GETITEMDATA, item, 0) ;
                  KeyDialogRemove (Dlg->Keys, Dlg->Command, (BYTE) HIWORD (data), LOWORD (data)) ;
                  Commit () ;
                  UpdateRow (Dlg->Command) ;
                  FillCurrent () ;
                  SetStatus () ;
                }
                return (TRUE) ;

           case IDC_KEYS_RESETONE :
                if (Dlg->Command >= 0)
                {
                  KeyDialogResetCommand (Dlg->Keys, Dlg->Command) ;
                  Commit () ;
                  UpdateRow (Dlg->Command) ;
                  FillCurrent () ;
                  SetStatus () ;
                }
                return (TRUE) ;

           case IDC_KEYS_RESETALL :
                {
                  std::string q = std::string ("Put every key back to the keys of the ") + KeySetNames [KeySetActive].Label + " key set?\n\nThis cannot be undone." ;
                  if (MessageBox (GetAncestor (hDlg, GA_ROOT), q.c_str (), "Key Bindings", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
                    KeyPageRestoreDefaults () ;
                }
                return (TRUE) ;

           case IDC_KEYS_EDITFILE :
                if (!KeymapCreateFile ())
                {
                  ShowMessage (("Could not create " + KeysFileName ()).c_str (), MB_ICONEXCLAMATION) ;
                  return (TRUE) ;
                }
                OptionsCloseAndOpen (KeysFileName ().c_str ()) ;   // the dialog closes, then the file opens in the editor
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

// Editor > Key Bindings: the Options dialog on its Keyboard page
void ShowKeyBindingsDialog (void)
{
  ShowOptionsDialog (OptionsPageKeys) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the first-start question: the classic keys or the Standard set. The list of differences is made from the sets' tables
// and shown under the buttons on request. Closing the dialog keeps the classic keys.

static INT_PTR CALLBACK KeySetQuestionProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  RECT        r ;

  switch (message)
  {
    case WM_INITDIALOG :
         {
           std::string list = KeySetDifferences (ksClassic, ksStandard) ;
           SetDlgItemText (hDlg, IDC_KEYSET_LIST, list.c_str ()) ;
           // the list is hidden at first: the dialog ends below the button that shows it
           HWND show = GetDlgItem (hDlg, IDC_KEYSET_SHOW) ;
           GetWindowRect (show, &r) ;
           MapWindowPoints (NULL, hDlg, (POINT *) &r, 2) ;
           RECT client ;
           GetClientRect (hDlg, &client) ;
           RECT window ;
           GetWindowRect (hDlg, &window) ;
           int cut = client.bottom - (r.bottom + (r.bottom - r.top) / 2) ;
           SetWindowPos (hDlg, NULL, 0, 0, window.right - window.left, window.bottom - window.top - cut, SWP_NOMOVE | SWP_NOZORDER) ;
           SetWindowLongPtr (hDlg, DWLP_USER, cut) ;
           SetFocus (GetDlgItem (hDlg, IDC_KEYSET_CLASSIC)) ;
         }
         return (FALSE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDC_KEYSET_CLASSIC :
           case IDCANCEL :
                EndDialog (hDlg, ksClassic) ;
                return (TRUE) ;

           case IDC_KEYSET_STANDARD :
                EndDialog (hDlg, ksStandard) ;
                return (TRUE) ;

           case IDC_KEYSET_SHOW :
                {
                  int cut = (int) GetWindowLongPtr (hDlg, DWLP_USER) ;
                  if (cut <= 0)
                    return (TRUE) ;
                  GetWindowRect (hDlg, &r) ;
                  SetWindowPos (hDlg, NULL, 0, 0, r.right - r.left, r.bottom - r.top + cut, SWP_NOMOVE | SWP_NOZORDER) ;
                  SetWindowLongPtr (hDlg, DWLP_USER, 0) ;
                  ShowWindow (GetDlgItem (hDlg, IDC_KEYSET_LIST), SW_SHOW) ;
                  EnableWindow (GetDlgItem (hDlg, IDC_KEYSET_SHOW), FALSE) ;
                  SetFocus (GetDlgItem (hDlg, IDC_KEYSET_LIST)) ;
                }
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

int ShowKeySetQuestion (HWND Parent)
{
  INT_PTR result = DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_KEYSET), Parent, KeySetQuestionProc, 0) ;

  return (result == ksStandard ? ksStandard : ksClassic) ;
}
