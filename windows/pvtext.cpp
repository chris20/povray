//******************************************************************************
///
/// @file windows/pvtext.cpp
///
/// This module implements message and message display routines for Windows.
///
/// @author Christopher J. Cason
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

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <commctrl.h>
#include <setjmp.h>
#include <string.h>

#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvguiext.h"
#include "pvedit.h"
#include "pvdpi.h"
#include "cmedit\msgpane.h"
#include "pvmsgmodel.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

#define MAX_SEEK_INDEX            1024

typedef struct
{
  unsigned              Line ;
  unsigned short        Offset ;
} seekStruct ;

typedef struct
{
  int         id ;
  int         resid ;
  int         flags ;
  char        *text ;
} toolbarStruct ;

int                     listbox_xchar ;
int                     listbox_ychar ;
int                     EditFileCount ;
int                     toolbar_cmdline_width ;
int                     toolbar_combobox_width ;
int                     bandWidths [8] ;
int                     message_output_x = -1 ;
std::string             open_line ;
bool                    open_line_replaces_last ;
char                    listbox_font_name [] = "Lucida Console" ;
char                    line_buffer [2048] ;
char                    *EditFiles [MAX_EDIT_FILES] ;
unsigned                listbox_font_size = 8 ;
unsigned                listbox_font_weight = FW_NORMAL ;
unsigned                editor_line_number ;
unsigned                editor_char_pos ;
unsigned                editor_offset ;
unsigned                seek_entry_count ;
HFONT                   listbox_font ;
HFONT                   tab_font ;
char                    sbToolText[512];
TOOLINFO                sbToolInfo;
seekStruct              seek_entries [MAX_SEEK_INDEX] ;
HIMAGELIST              ToolImages1 ;
HIMAGELIST              ToolImages2 ;

extern int              statistics_count ;
extern int              delay_next_status ;
extern int              seconds_for_last_line ;
extern char             tool_help [MAX_TOOLCMD] [MAX_TOOLHELPTEXT] ;
extern char             requested_render_file [] ;
extern char             source_file_name [] ;
extern char             NetworkAddress [_MAX_PATH] ;
extern char             PovStatusPanelWinClass [] ;
extern bool             ListenMode ;
extern bool             ControlMode ;
extern void             *CurrentEditor ;
extern time_t           quit ;
extern unsigned         window_count ;
extern unsigned         statusheight ;
extern unsigned         screen_depth ;
extern unsigned         render_width ;
extern unsigned         ThreadCount ;
extern HWND             main_window ;
extern HWND             message_window ;
extern HWND             hToolComboBox ;
extern HWND             window_list [MAX_WINDOWS] ;
extern HWND             toolbar_combobox ;
extern HWND             aux_toolbar_window ;
extern HWND             statuspanel ;
extern HWND             StatusWindow ;
extern HWND             StatusTooltip ;
extern HWND             toolbar_cmdline ;
extern HWND             toolbar_window ;
extern int              main_dpi ;
extern bool             IsWin32 ;
extern bool             IsW95UserInterface ;
extern bool             use_toolbar ;
extern bool             resizing ;
extern bool             exit_after_render ;
extern bool             demo_mode ;
extern bool             debugging ;
extern bool             render_requested ;
extern bool             noexec ;
extern bool             NoRestore ;
extern bool             rendering ;
extern bool             run_renderer ;
extern bool             rendering_animation ;
extern bool             no_status_output ;
extern bool             stop_rendering ;
extern bool             benchmark_mode;
extern HBITMAP          hBmpRendering ;

int                     toolbar_ids [] = {
                                          CM_FILENEW,
                                          CM_FILEOPEN,
                                          CM_FILESAVE,
                                          CM_FILEQUEUE,
                                          CM_RENDERSHOW,
                                          CM_COMMANDLINE,
                                          CM_SOURCEFILE,
                                          CM_FILERENDER,
                                          CM_RENDERSLEEP | 0x8000,
                                         } ;

#define MAX_TOOLS       (sizeof (toolbar_ids) / sizeof (int))

toolbarStruct           maintools [] =
                        {
                          {CM_FILENEW,       BMP_TOOLFILENEW,              0x00, "New"},
                          {CM_FILEOPEN,      BMP_TOOLFILEOPEN,             0x00, "Open"},
                          {CM_FILESAVE,      BMP_TOOLFILESAVE,             0x00, "Save"},
                          {CM_FILECLOSE,     BMP_TOOLFILECLOSE,            0x00, "Close"},
                          {CM_FILEQUEUE,     BMP_TOOLFILEQUEUE,            0x00, "Queue"},
                          {CM_RENDERSHOW,    BMP_TOOLRENDERSHOW,           0x00, "Show"},
                          {CM_RENDERCLOSE,   BMP_TOOLRENDERCLOSE,          0x02, "Hide"},
                          {CM_COMMANDLINE,   BMP_TOOLCMDLINE,              0x00, "Ini"},
                          {CM_SOURCEFILE,    BMP_TOOLSOURCEFILE,           0x00, "Sel-Run"},
                          {CM_FILERENDER,    BMP_TOOLFILERENDER,           0x00, "Run"},
                          {CM_STOPRENDER,    BMP_TOOLSTOPRENDER,           0x02, "Stop"},
                          {CM_RENDERSLEEP,   BMP_TOOLSLEEP,                0x01, "Pause"},
                          {CM_SHOWMAINWINDOW,BMP_TOOLSYSTRAY,              0x00, "Tray"},
                          {0,                0,                            0x00, NULL}
                        } ;

#define MAX_MAIN_TOOLS  (sizeof (maintools) / sizeof (toolbarStruct) - 1)

toolbarStruct           auxtools [] =
                        {
                          {CM_HELPPOVWIN,    BMP_TOOLHELPCONT,             0x00, "POV-Win"},
                          {CM_HELPSCENE,     BMP_TOOLHELPPOVRAY,           0x00, "Scene"},
                          {CM_GOPOVRAYORG,   BMP_TOOLGOPOVRAY,             0x00, "POV Site"},
                          {0,                0,                            0x00, NULL}
                        } ;

#define MAX_AUX_TOOLS   (sizeof (auxtools) / sizeof (toolbarStruct) - 1)

static bool is_horz_line (const char *s)
{
  if (strlen (s) < 70)
    return (false) ;

  while (*s)
    if (*s++ != '-')
      return (false) ;

  return (true) ;
}

// the open line of buffer_message: text without a final line end stays open and the next call continues it.
// message_output_x is the column the next character goes to (-1: no open line); after a carriage return the
// characters overwrite the line from its start.
static const char *buffer_str (const char *s, lftype *lf)
{
  bool                  started ;
  unsigned char         c ;

  if (s == NULL)
  {
    message_output_x = -1 ;
    open_line_replaces_last = false ;
    return (NULL) ;
  }
  *lf = None ;
  started = message_output_x != -1 ;
  if (message_output_x == -1)
  {
    message_output_x = 0 ;
    open_line.clear () ;
  }
  while (*s)
  {
    c = (unsigned char) *s ;
    switch (c)
    {
      case '\r' : message_output_x = 0 ;
                  *lf = CR ;
                  started = true ;
                  break ;
      case '\n' : message_output_x = -1 ;
                  *lf = LF ;
                  return (++s) ;
      case '\f' : if (started)
                  {
                    message_output_x = -1 ;
                    *lf = LF ;
                    return (++s) ;
                  }
                  break ;
      case '\b' : if (message_output_x > 0)
                    open_line.resize (--message_output_x) ;
                  started = true ;
                  break ;
      default   : // bytes above 0x7f are characters of the ANSI code page
                  if (c >= 0x80 || isprint (c))
                  {
                    if ((size_t) message_output_x < open_line.size ())
                      open_line [message_output_x] = (char) c ;
                    else
                      open_line += (char) c ;
                    message_output_x++ ;
                    started = true ;
                  }
                  break ;
    }
    s++ ;
  }
  // nothing that starts a line (a lone \f, unprintable characters): there is still no open line
  if (!started)
    message_output_x = -1 ;
  return (s) ;
}

static MessagePaneKind pane_kind (msgtype message_type)
{
  switch (message_type)
  {
    case mWarning :
         return (mpkWarning) ;

    case mFatal :
         return (mpkError) ;

    case mDebug :
         return (mpkDebug) ;

    case mDivider :
    case mHorzLine :
         return (mpkDivider) ;

    default :
         return (mpkNormal) ;
  }
}

void buffer_message (msgtype message_type, const char *s, bool addLF)
{
  lftype                lf ;
  MessagePaneKind       kind ;

  ExternalBufferMessage (message_type, (LPSTR) s) ;

  while (*s)
  {
    s = buffer_str (s, &lf) ;
    kind = pane_kind (is_horz_line (open_line.c_str ()) ? mHorzLine : message_type) ;
    switch (lf)
    {
      case None :
           // the open line is shown as the pane's last line, or after a carriage return in place of the line it replaced
           if (message_output_x == -1)
             break ;
           if (open_line_replaces_last)
             msgmodel_replace_last_line (kind, open_line.data (), open_line.size ()) ;
           else
             msgmodel_open_line (kind, open_line.data (), open_line.size ()) ;
           break ;

      case CR :
           open_line_replaces_last = true ;
           msgmodel_replace_last_line (kind, open_line.data (), open_line.size ()) ;
           break ;

      case LF :
           open_line_replaces_last = false ;
           msgmodel_close_open_line (kind, open_line.data (), open_line.size ()) ;
           break ;
    }
  }

  if (addLF)
    buffer_message (message_type, "\n", false) ;
}

// one line of a stream message, with the divider rules of the stream path
static void add_stream_line (msgtype message_type, const char *str, size_t length)
{
  if (message_type == mWarning && length >= 6 && strncmp (str, "File: ", 6) == 0)
    msgmodel_line (mpkDivider, "", 0) ;
  if (message_type == mStatistics)
    if ((length == 16 && strncmp (str, "Scene Statistics", 16) == 0) || (length == 17 && strncmp (str, "Render Statistics", 17) == 0))
      msgmodel_line (mpkDivider, "", 0) ;

  if (length >= 15 && strncmp (str, "---------------", 15) == 0)
    message_type = mDivider ;

  msgmodel_line (pane_kind (message_type), str, length) ;
}

void buffer_stream_message (msgtype message_type, const char *s)
{
  const char  *end ;

  if (message_type == mUnknown)
  {
      if (strncmp (s, "File: ", 6) == 0)
        message_type = mWarning;
      else if (strncmp (s, "Shutdown", 8) == 0)
        message_type = mWarning;
  }

  // since the POVMS streams don't try fancy stuff with CR's and backspaces
  // we can simplify the above code. all data passed to us is implicitly
  // terminated by an LF. embedded LF's are permitted and a terminating LF
  // implies two LF's (due to above).
  ExternalBufferMessage (message_type, (LPSTR) s) ;
  ExternalBufferMessage (message_type, "\n") ;

  // the lines are stored whole (\r\n and \r\r count as one line end): the pane wraps them for display
  for (;;)
  {
    for (end = s ; *end != '\0' && *end != '\r' && *end != '\n' ; end++)
      ;
    add_stream_line (message_type, s, end - s) ;
    if (*end == '\0')
      break ;
    while (*end == '\r' && (end [1] == '\r' || end [1] == '\n'))
      end++ ;
    s = end + 1 ;
  }
}

// A warning or error from the front end, with its parts. The GUI-extension hook gets what it got when these were
// flattened to a stream message (the divider before an error included); the pane gets an item, without the divider.
void buffer_item_message (msgtype message_type, MessageItemType item_type, const std::string& message,
                          const std::string& file, int line, int column, bool divider)
{
  char                  str [32] ;
  std::string           flat ;

  if (divider)
  {
    ExternalBufferMessage (mDivider, "-") ;
    ExternalBufferMessage (mDivider, "\n") ;
  }
  if (!file.empty ())
  {
    flat = "\"" + file + "\"" ;
    if (line > 0)
    {
      sprintf (str, " line %u", line) ;
      flat += str ;
    }
    flat += ": " ;
  }
  flat += message ;
  ExternalBufferMessage (message_type, (LPSTR) flat.c_str ()) ;
  ExternalBufferMessage (message_type, "\n") ;
  msgmodel_item (item_type, message, file, line, column) ;
}

void buffer_frame_message (int frame, int totalFrames)
{
  ExternalBufferMessage (mDivider, "-") ;
  ExternalBufferMessage (mDivider, "\n") ;
  msgmodel_render_frame (frame, totalFrames) ;
}

// the text of a printf-style call, however long
static std::string format_message (const char *format, va_list arg_ptr)
{
  int                   length ;
  va_list               args ;
  std::string           str ;

  va_copy (args, arg_ptr) ;
  length = _vscprintf (format, args) ;
  va_end (args) ;
  if (length <= 0)
    return (str) ;
  str.resize (length + 1) ;
  vsnprintf (&str [0], length + 1, format, arg_ptr) ;
  str.resize (length) ;
  return (str) ;
}

static void debug_message (const std::string& str)
{
  time_t                t ;

  time (&t) ;
  std::string out (ctime (&t) + 11, 9) ;
  out += str ;
  OutputDebugString (out.c_str ()) ;
}

void message_printf (const char *format, ...)
{
  va_list               arg_ptr ;

  va_start (arg_ptr, format) ;
  std::string str = format_message (format, arg_ptr) ;
  va_end (arg_ptr) ;
  if (debugging)
    debug_message (str) ;
  buffer_message (mIDE, str.c_str ()) ;
}

void wrapped_printf (const char *format, ...)
{
  va_list               arg_ptr ;

  va_start (arg_ptr, format) ;
  std::string str = format_message (format, arg_ptr) ;
  va_end (arg_ptr) ;
  if (debugging)
    debug_message (str) ;
  if (!str.empty () && str [str.size () - 1] == '\n')
    str.resize (str.size () - 1) ;
  buffer_stream_message (mIDE, str.c_str ()) ;
}

void status_printf (int nSection, const char *format, ...)
{
  char                  str [2048] ;
  va_list               arg_ptr ;

  va_start (arg_ptr, format) ;
  vsprintf (str, format, arg_ptr) ;
  va_end (arg_ptr) ;
  say_status_message (nSection, str) ;
}

char *clean_str (const char *s)
{
  char        *s1 ;
  static char str [512] ;

  if (strlen (s) > 511)
    return ("Internal error : string too long in clean_str") ;
  for (s1 = str ; *s ; s++)
    if (*s >= ' ')
      *s1++ = *s ;
  *s1 = '\0' ;
  return (str) ;
}

void get_lblogfont (HDC hdc, LOGFONT *lf)
{
  memset (lf, 0, sizeof (LOGFONT)) ;
  lf->lfHeight = -MulDiv (listbox_font_size, main_dpi, 72) ;
  lf->lfWeight = listbox_font_weight ;
  lf->lfPitchAndFamily = FIXED_PITCH | FF_MODERN ;
  lf->lfCharSet = DEFAULT_CHARSET ;
  lf->lfQuality = PROOF_QUALITY ;
  strncpy (lf->lfFaceName, listbox_font_name, sizeof (lf->lfFaceName) - 1) ;
}

int create_listbox_font (HDC hdc, LOGFONT *lf)
{
  HFONT       hfontOld ;
  TEXTMETRIC  tm ;

  if ((listbox_font = CreateFontIndirect (lf)) == NULL)
    return (1) ;
  hfontOld = (HFONT)SelectObject (hdc, listbox_font) ;
  GetTextMetrics (hdc, &tm) ;
  listbox_xchar = tm.tmAveCharWidth ;
  listbox_ychar = tm.tmHeight + tm.tmExternalLeading ;
  SelectObject (hdc, hfontOld) ;
  return (0) ;
}

// The font of the File Queue and licence lists; listbox_xchar and listbox_ychar also size the main window's first
// placement and the list dialogs
void initialise_list_font (void)
{
  LOGFONT     lf ;
  HDC         hdc = GetDC (NULL) ;

  get_lblogfont (hdc, &lf) ;
  if (create_listbox_font (hdc, &lf) != 0)
  {
    strcpy (lf.lfFaceName, "Courier New") ;
    // the program goes on without the font; an unattended start without the message, which nobody would answer
    if (create_listbox_font (hdc, &lf) != 0 && !UnattendedStart ())
      PovMessageBox ("Failed to create listbox font", "Initialize Message Display") ;
  }
  ReleaseDC (NULL, hdc) ;
}

// the list font again, for the main window's new DPI; the message pane redoes its own pixel sizes (its
// font is in points, which Scintilla rescales)
void rebuild_list_font (void)
{
  LOGFONT     lf ;
  HFONT       oldListbox = listbox_font ;
  HDC         hdc = GetDC (NULL) ;

  get_lblogfont (hdc, &lf) ;
  if (create_listbox_font (hdc, &lf) == 0)
  {
    if (oldListbox != NULL)
      DeleteObject (oldListbox) ;
  }
  else
    listbox_font = oldListbox ;
  ReleaseDC (NULL, hdc) ;
  MessagePaneDpiChanged (main_dpi) ;
}

// the pane's look from the editor's settings ([Messages] in pvedit.ini, the colour scheme, the font); called when the
// pane is created and whenever one of them changes
void update_message_pane_style (void)
{
  MessagePaneStyle      style ;

  memset (&style, 0, sizeof (style)) ;
  EditGetMessageLook (&style) ;
  MessagePaneSetStyle (&style) ;
}

// The old message window's font ([Messages] Font and FontSize in pvengine.ini) becomes the pane's, once, if it was not
// that window's default; nothing else of the old window's settings is read
static void carry_over_message_font (void)
{
  char        face [LF_FACESIZE] ;

  if (!EditMessageOldFontPending ())
    return ;
  GetHKCU ("Messages", "Font", "Lucida Console", face, sizeof (face)) ;
  unsigned size = GetHKCU ("Messages", "FontSize", 8) ;
  EditCarryOverMessageFont (face, (int) size * 100, _stricmp (face, "Lucida Console") == 0 && size == 8) ;
}

int initialise_message_display (void)
{
  if (message_window == NULL)
  {
    PovMessageBox ("Message Window does not exist", "Initialize Message Display - Fatal Error") ;
    return (1) ;
  }
  if (!MessagePaneCreate (message_window))
  {
    PovMessageBox ("Failed to create the message pane", "Initialize Message Display - Fatal Error") ;
    return (1) ;
  }
  carry_over_message_font () ;
  msgmodel_initialise () ;
  update_message_pane_style () ;
  buffer_str (NULL, NULL) ;
  return (0) ;
}

void clear_messages (bool print)
{
  buffer_str (NULL, NULL) ;
  msgmodel_clear () ;
  if (print)
    message_printf ("Messages cleared.\n") ;
  msgmodel_resume () ;
}

bool copy_text_to_clipboard(const char *text)
{
  char        *s ;
  HGLOBAL     hText ;

  if (!OpenClipboard(main_window))
    return false;
  if ((hText = GlobalAlloc (GMEM_MOVEABLE | GMEM_DDESHARE, strlen(text) + 1)) == NULL)
  {
    CloseClipboard() ;
    return false;
  }
  if ((s = (char *) GlobalLock (hText)) == NULL)
  {
    GlobalFree(hText);
    CloseClipboard() ;
    return false;
  }
  strcpy(s, text);
  GlobalUnlock(hText);
  EmptyClipboard() ;
  bool result = SetClipboardData(CF_TEXT, hText) != NULL;
  // the clipboard owns the memory only if it took it
  if (!result)
    GlobalFree(hText);
  CloseClipboard() ;
  return result;
}

// Edit > Copy All: the selection, or all of the text when nothing is selected
void dump_pane_to_clipboard (void)
{
  MessagePaneCopy (true) ;
}

void draw_ordinary_listbox (DRAWITEMSTRUCT *d, bool fitpath)
{
  int         oldMode ;
  int         dividerStep ;
  int         width ;
  int         length ;
  char        str [MAX_PATH] ; // TODO FIXME - this isn't safe
  RECT        rect ;
  HPEN        hpen1 ;
  HPEN        hpen2 ;
  HPEN        hpenOld ;
  HFONT       oldFont ;
  COLORREF    oldBackground ;
  COLORREF    oldForeground ;

  if (d->itemID == -1)
    return ;
  hpen1 = CreatePen (PS_SOLID, 1, GetSysColor (COLOR_BTNHIGHLIGHT)) ;
  hpen2 = CreatePen (PS_SOLID, 1, GetSysColor (COLOR_BTNSHADOW)) ;
  hpenOld = (HPEN) SelectObject (d->hDC, hpen2) ;
  oldFont = (HFONT) SelectObject (d->hDC, listbox_font) ;
  oldMode = SetBkMode (d->hDC, TRANSPARENT) ;
  oldForeground = SetTextColor (d->hDC, GetSysColor (d->itemState & ODS_SELECTED ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)) ;
  oldBackground = SetBkColor (d->hDC, GetSysColor (d->itemState & ODS_SELECTED ? COLOR_HIGHLIGHT : COLOR_WINDOW)) ;
  dividerStep = listbox_ychar / 2 - 1 ;

  rect = d->rcItem ;
  rect.left += listbox_xchar ;
  rect.right -= listbox_xchar ;
  width = (rect.right - rect.left) / listbox_xchar ;
  SendMessage (d->hwndItem, LB_GETTEXT, d->itemID, (LPARAM) str) ;
  if (strncmp (str, "----------------", 16) == 0)
  {
    MoveToEx (d->hDC, rect.left, rect.top + listbox_ychar - dividerStep, NULL) ;
    SelectObject (d->hDC, hpen2) ;
    LineTo (d->hDC, rect.left, rect.top + dividerStep) ;
    LineTo (d->hDC, rect.right - listbox_xchar, rect.top + dividerStep) ;
    SelectObject (d->hDC, hpen1) ;
    LineTo (d->hDC, rect.right - listbox_xchar, rect.top + listbox_ychar - dividerStep) ;
    LineTo (d->hDC, rect.left, rect.top + listbox_ychar - dividerStep) ;
  }
  else
  {
    if (fitpath)
    {
      length = (int) strlen (str) ;
      if (length > width)
      {
        if (str [1] == ':' && isPathSeparator(str [2]))
        {
          memcpy (str + 3, "...", 3) ;
          strcpy (str + 6, str + length - width + 6) ;
        }
      }
    }
    ExtTextOut (d->hDC, rect.left, rect.top, ETO_CLIPPED | ETO_OPAQUE, &rect, str, (int) strlen (str), NULL) ;
  }

  SetBkColor (d->hDC, oldBackground) ;
  SetTextColor (d->hDC, oldForeground) ;
  SetBkMode (d->hDC, oldMode) ;
  SelectObject (d->hDC, oldFont) ;
  SelectObject (d->hDC, hpenOld) ;
  DeleteObject (hpen1) ;
  DeleteObject (hpen2) ;
}

void handle_menu_select (WPARAM wParam, LPARAM lParam)
{
  char        str [128] ;
  UINT        id = LOWORD (wParam) ;
  UINT        own ;

  // The status line follows every highlight: the editor shows the help of the items it knows (and keeps no record of
  // them here), so the last item seen here may well need its text again. A submenu's title (MF_POPUP: the low word is
  // its position) and the closing of the menu (0xFFFF) clear it.
  if ((HIWORD (wParam) & MF_POPUP) != 0)
  {
    say_status_message (StatusMessage, "") ;
    return ;
  }
  if (id >= CM_FIRSTGUIEXT && id <= CM_LASTGUIEXT)
  {
    say_status_message (StatusMessage, ExternalMenuTip (id)) ;
    return ;
  }
  if (id >= CM_FIRSTTOOL && id <= CM_LASTTOOL)
  {
    say_status_message (StatusMessage, tool_help [id - CM_FIRSTTOOL]) ;
    return ;
  }
#ifdef RTR_SUPPORT
  // the camera items of the Video Source menu are made when it opens; its placeholder has no text
  if (id >= CM_FIRSTVIDEOSOURCE && id <= CM_LASTVIDEOSOURCE)
  {
    say_status_message (StatusMessage, get_video_source_menu_name (id) != NULL ? "Use this camera for the video capture images of scenes." : "") ;
    return ;
  }
#endif
  if ((own = message_pane_menu_help (id, (HMENU) lParam)) != 0)
    id = own ;
  if (LoadString (hInstance, id, str, sizeof (str)) != 0)
    say_status_message (StatusMessage, str) ;
  else
    say_status_message (StatusMessage, "") ;
}

void resize_windows (unsigned left, unsigned top, unsigned width, unsigned height)
{
  MoveWindow (message_window, left, top, width, height, false) ;
}

FILE *editor_stream_init (void)
{
  editor_line_number = 0 ;
  editor_char_pos = 0 ;
  editor_offset = 0 ;
  seek_entry_count = 0 ;
  line_buffer [0] = '\0' ;
  return (POV_INTERNAL_STREAM) ;
}

int editor_ftell (void)
{
  if (seek_entry_count >= MAX_SEEK_INDEX)
  {
    PovMessageBox ("Seek index overflow ; render scene from outside editor", "Error") ;
    if (!quit)
      quit = time (NULL) ;
    return (-1) ;
  }
  if (editor_char_pos)
  {
    seek_entries [seek_entry_count].Line = editor_line_number ;
    seek_entries [seek_entry_count++].Offset = editor_char_pos - 1 ;
  }
  seek_entries [seek_entry_count].Line = editor_line_number ;
  seek_entries [seek_entry_count].Offset = editor_char_pos ;
  return (seek_entry_count++) ;
}

int editor_fseek (long offset, int whence)
{
  if (whence != 0)
    return (-1) ;
  editor_line_number = seek_entries [offset].Line ;
  editor_char_pos = seek_entries [offset].Offset ;
// FIXME
//if (Edit.GetLine (CurrentEditor, editor_line_number, line_buffer, sizeof (line_buffer) - 1) == false)
//{
//  PovMessageBox ("Seek index error ; render scene from outside editor", "Error") ;
//  if (!quit)
//    quit = time (NULL) ;
//  return (-1) ;
//}
  return (0) ;
}

int editor_getc (void)
{
  if (line_buffer [editor_char_pos] == '\0')
  {
// FIXME
//  if (Edit.GetLine (CurrentEditor, ++editor_line_number, line_buffer, sizeof (line_buffer) - 2) == false)
//    return (EOF) ;
    editor_char_pos = 0 ;
    strcat (line_buffer, "\n") ;
  }
  return (line_buffer [editor_char_pos++]) ;
}

FILE *pov_fopen (const char *filename, const char *mode)
{
  if (filename == NULL)
    return (editor_stream_init ()) ;
  else
    return (fopen (filename, mode)) ;
}

int pov_fclose (FILE *stream)
{
  if (stream != POV_INTERNAL_STREAM)
    return (fclose (stream)) ;
  else
    return (0) ;
}

int pov_getc (FILE *stream)
{
  return (stream == POV_INTERNAL_STREAM ? editor_getc () : getc (stream)) ;
}

int pov_fseek (FILE *stream, long offset, int whence)
{
  return (stream == POV_INTERNAL_STREAM ? editor_fseek (offset, whence) : fseek (stream, offset, whence)) ;
}

int pov_ftell (FILE *stream)
{
  return (stream == POV_INTERNAL_STREAM ? editor_ftell () : ftell (stream)) ;
}

void add_edit_file (char *file)
{
  if (strlen (file) == 0)
  {
    PovMessageBox ("Empty filename after /EDIT", "Edit File") ;
    return ;
  }
  if (EditFileCount == MAX_EDIT_FILES)
    return ;
  if (strpbrk (file, "*?") != NULL)
  {
    PovMessageBox ("Filename may not contain wildcards", "Edit File") ;
    return ;
  }
  EditFiles [EditFileCount++] = _strdup (file) ;
}

void add_render_file (char *file)
{
  static bool first = true ;

  if (strlen (file) == 0)
  {
    PovMessageBox ("Empty filename after /RENDER", "Render File") ;
    return ;
  }
  if (!first)
  {
    PovMessageBox ("Only one /RENDER file may be specified", "Render File") ;
    return ;
  }
  if (strpbrk (file, "*?") != NULL)
  {
    PovMessageBox ("Filename may not contain wildcards", "Render File") ;
    return ;
  }
  first = false ;
  strcpy (requested_render_file, file) ;
  render_requested = true ;
}

// copies the file name at s to filename, whose size is given; returns NULL if it does not fit
char *extract_file (char *filename, size_t size, char *s)
{
  bool        startsWithQuote = false ;
  bool        inDoubleQuote = false ;
  char        *end = filename + size - 1 ;

  while (*s == ' ' || *s == '\t')
    s++ ;
  // a single quote is a legitimate part of a filename under windows, so we
  // treat it as a special case only if the first character is one.
  if (*s == '\'')
  {
    startsWithQuote = true;
    s++;
  }
  while (*s)
  {
    switch (*s)
    {
      case '"' :
           if (inDoubleQuote)
           {
             *filename = '\0' ;
             return (++s) ;
           }
           inDoubleQuote = true ;
           break ;

      case '\'' :
           if (startsWithQuote && (s[1] == ' ' || s[1] == '\t' || s[1] == '\0'))
           {
             *filename  = '\0' ;
             return (++s) ;
           }
           if (filename == end)
             return (NULL) ;
           *filename++ = *s ;
           break ;

      case ' ' :
      case '\t' :
           if (!inDoubleQuote && !startsWithQuote)
           {
             *filename  = '\0' ;
             return (s) ;
           }
           if (filename == end)
             return (NULL) ;
           *filename++ = *s ;
           break ;

      default :
           if (filename == end)
             return (NULL) ;
           *filename++ = *s ;
           break ;
    }
    s++ ;
  }
  *filename  = '\0' ;
  return (s) ;
}

static char *filename_too_long (const char *command)
{
  char        str [128] ;

  sprintf (str, "Filename following '/%.32s' on commandline is too long", command) ;
  PovMessageBox (str, "Commandline processing error") ;
  return (NULL) ;
}

static char *command_too_long (const char *command)
{
  char        str [128] ;

  sprintf (str, "Command '/%.32s...' on commandline is too long", command) ;
  PovMessageBox (str, "Commandline processing error") ;
  return (NULL) ;
}

static char *options_too_long (size_t limit)
{
  char        str [128] ;

  sprintf (str, "Options on commandline are too long (the limit is %u characters)", (unsigned) limit) ;
  PovMessageBox (str, "Commandline processing error") ;
  return (NULL) ;
}

// The settings folder given with /INIDIR, found before anything else reads the settings: the command line is walked as
// preparse_commandline walks it (a '/' after a blank starts a command; the file names of /EDIT, /RENDER, /EDITDLLPATH,
// /LISTEN and /CONTROL are stepped over with extract_file, so a '/' inside one is never taken for a command), and only
// /INIDIR is acted on here; preparse_commandline itself then reports anything else that is wrong. Returns 1 with the
// folder as given in Dir, 0 if the switch is not there, or -1 after a message (no folder, too long, given twice).
int preparse_settings_dir (char *s, char *Dir, size_t size)
{
  char        last = ' ' ;
  char        commandstr [256] ;
  char        filename [_MAX_PATH] ;
  int         found = 0 ;

  while (*s)
  {
    if (*s == '/' && (last == ' ' || last == '\t'))
    {
      char *command = commandstr ;
      while (*++s && *s != ' ' && *s != '\t')
        if (command < commandstr + sizeof (commandstr) - 1)
          *command++ = *s ;
      *command = '\0' ;
      last = *s ;
      bool takesFile = _stricmp (commandstr, "EDIT") == 0 || _stricmp (commandstr, "RENDER") == 0 ||
                       _stricmp (commandstr, "EDITDLLPATH") == 0 || _stricmp (commandstr, "LISTEN") == 0 ||
                       _stricmp (commandstr, "CONTROL") == 0 ;
      if (_stricmp (commandstr, "INIDIR") == 0)
      {
        if (found)
        {
          PovMessageBox ("'/INIDIR' may be given only once", "Commandline processing error") ;
          return (-1) ;
        }
        if ((s = extract_file (Dir, size, s)) == NULL)
        {
          filename_too_long (commandstr) ;
          return (-1) ;
        }
        if (Dir [0] == '\0')
        {
          PovMessageBox ("A folder must follow '/INIDIR'", "Commandline processing error") ;
          return (-1) ;
        }
        found = 1 ;
      }
      else if (takesFile && (s = extract_file (filename, sizeof (filename), s)) == NULL)
        return (0) ;                                // preparse_commandline says what is wrong
      while (*s == ' ')
        s++ ;
      continue ;
    }
    last = *s++ ;
  }
  return (found) ;
}

// Whether the command line asks for an unattended start (/EXIT, /DEMO or /BENCHMARK), known before anything can show a
// message or write a setting: the line is walked step for step as preparse_commandline walks it, with no side effects
// (no message, no flag, no file added). Where preparse_commandline would stop with a message, this stops too and gives
// what it has found up to there, as preparse_commandline would have set the flags up to there. Any change to the
// commands preparse_commandline knows, or to how it steps over them, must be made here as well.
bool preparse_unattended (char *s)
{
  char        last = ' ' ;
  char        commandstr [256] ;
  char        filename [_MAX_PATH] ;
  size_t      copied = 0 ;                          // the characters preparse_commandline would copy to its outstr
  bool        found = false ;

  while (*s)
  {
    if (*s == '/' && (last == ' ' || last == '\t'))
    {
      char *command = commandstr ;
      while (*++s && *s != ' ' && *s != '\t')
      {
        if (command == commandstr + sizeof (commandstr) - 1)
          return (found) ;                          // command_too_long
        *command++ = *s ;
      }
      *command = '\0' ;
      last = *s ;
      if (commandstr [0] == '\0')
        return (found) ;                            // an empty command
      if (_stricmp (commandstr, "EXIT") == 0 || _stricmp (commandstr, "DEMO") == 0 || _stricmp (commandstr, "BENCHMARK") == 0)
        found = true ;
      else if (_stricmp (commandstr, "EDIT") == 0 || _stricmp (commandstr, "RENDER") == 0 ||
               _stricmp (commandstr, "EDITDLLPATH") == 0 || _stricmp (commandstr, "INIDIR") == 0)
      {
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (found) ;                          // filename_too_long
      }
#ifdef POVMS_NETWORK_SUPPORT
      else if (_stricmp (commandstr, "LISTEN") == 0 || _stricmp (commandstr, "CONTROL") == 0)
      {
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)    // NetworkAddress is as long
          return (found) ;                          // filename_too_long
      }
#endif
      else if (_stricmp (commandstr, "THREADS") == 0)
      {
        int n ;
        while (*s == ' ')
          s++ ;
        if (sscanf (s, "%d", &n) != 1 || n < 1 || n > 255)
          return (found) ;                          // not a number, or out of range
        while (isdigit (*s))
          s++ ;
      }
      else if (_stricmp (commandstr, "DEBUG") != 0 && _stricmp (commandstr, "NOEXEC") != 0 &&
               _stricmp (commandstr, "NORESTORE") != 0 && _stricmp (commandstr, "NR") != 0)
        return (found) ;                            // an unrecognized command
      while (*s == ' ')
        s++ ;
      continue ;
    }
    if (copied == _MAX_PATH * 3 - 1)
      return (found) ;                              // options_too_long
    copied++ ;
    last = *s++ ;
  }
  return (found) ;
}

char *preparse_commandline (char *s)
{
  char        *out ;
  char        *command ;
  char        last = ' ' ;
  char        commandstr [256] ;
  char        filename [_MAX_PATH] ;
  static char outstr [_MAX_PATH * 3] ;

  out = outstr ;
  while (*s)
  {
    if (*s == '/' && (last == ' ' || last == '\t'))
    {
      command = commandstr ;
      while (*++s)
      {
        if (*s == ' ' || *s == '\t')
          break ;
        if (command == commandstr + sizeof (commandstr) - 1)
        {
          *command = '\0' ;
          return (command_too_long (commandstr)) ;
        }
        *command++ = *s ;
      }
      *command = '\0' ;
      last = *s ;
      if (strlen (commandstr) == 0)
      {
        PovMessageBox ("Empty command on commandline", "Commandline processing error") ;
        return (NULL) ;
      }
      if (_stricmp (commandstr, "EXIT") == 0)
      {
        exit_after_render = true ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "DEMO") == 0)
      {
        demo_mode = true ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "DEBUG") == 0)
      {
        debugging = true ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "EDIT") == 0)
      {
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        add_edit_file (filename) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "RENDER") == 0)
      {
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        add_render_file (filename) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "EDITDLLPATH") == 0)
      {
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        // a silent no-op since the editor was compiled into pvengine.exe, kept so old shortcuts and scripts still work
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "NOEXEC") == 0)
      {
        noexec = true ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "NORESTORE") == 0 || _stricmp (commandstr, "NR") == 0)
      {
        NoRestore = true ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "THREADS") == 0)
      {
        int n ;
        while (*s == ' ')
          s++ ;
        if (sscanf (s, "%d", &n) != 1)
        {
          PovMessageBox ("Invalid numerical value following '/THREADS'", "Commandline processing error") ;
          return (NULL) ;
        }
        if (n < 1 || n > 255)
        {
          PovMessageBox ("Invalid value for thread count (range 1-255)", "Commandline processing error") ;
          return (NULL) ;
        }
        ThreadCount = n ;
        while (isdigit (*s))
          s++ ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "BENCHMARK") == 0)
      {
        benchmark_mode = true ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "INIDIR") == 0)
      {
        // the settings folder: taken by preparse_settings_dir before the settings were read
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
#ifdef POVMS_NETWORK_SUPPORT
      if (_stricmp (commandstr, "LISTEN") == 0)
      {
        ListenMode = true ;
        if ((s = extract_file (NetworkAddress, sizeof (NetworkAddress), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "CONTROL") == 0)
      {
        ControlMode = true ;
        if ((s = extract_file (NetworkAddress, sizeof (NetworkAddress), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
#endif
      sprintf (outstr, "Unrecognized command '%s' on commandline", commandstr) ;
      PovMessageBox (outstr, "Commandline processing error") ;
      return (NULL) ;
    }
    if (out == outstr + sizeof (outstr) - 1)
      return (options_too_long (sizeof (outstr) - 1)) ;
    last = *out++ = *s++ ;
  }
  *out = '\0' ;
  return (outstr) ;
}

char *preparse_instance_commandline (char *s)
{
  char        *out ;
  char        *command ;
  char        last = ' ' ;
  char        commandstr [256] ;
  char        filename [_MAX_PATH] ;
  static char outstr [_MAX_PATH * 3] ;

  out = outstr ;
  while (*s)
  {
    if (*s == '/' && (last == ' ' || last == '\t'))
    {
      command = commandstr ;
      while (*++s)
      {
        if (*s == ' ' || *s == '\t')
          break ;
        if (command == commandstr + sizeof (commandstr) - 1)
        {
          *command = '\0' ;
          return (command_too_long (commandstr)) ;
        }
        *command++ = *s ;
      }
      *command = '\0' ;
      last = *s ;
      if (strlen (commandstr) == 0)
      {
        PovMessageBox ("Empty command on commandline", "Commandline processing error") ;
        return (NULL) ;
      }
      if (_stricmp (commandstr, "EXIT") == 0)
      {
        PovMessageBox ("Only /EDIT and /RENDER may be passed to previous instance", "Commandline processing error") ;
        return (NULL) ;
      }
      if (_stricmp (commandstr, "DEMO") == 0)
      {
        PovMessageBox ("Only /EDIT and /RENDER may be passed to previous instance", "Commandline processing error") ;
        return (NULL) ;
      }
      if (_stricmp (commandstr, "DEBUG") == 0)
      {
        PovMessageBox ("Only /EDIT and /RENDER may be passed to previous instance", "Commandline processing error") ;
        return (NULL) ;
      }
      if (_stricmp (commandstr, "NOEXEC") == 0)
      {
        PovMessageBox ("Only /EDIT and /RENDER may be passed to previous instance", "Commandline processing error") ;
        return (NULL) ;
      }
      if (_stricmp (commandstr, "THREADS") == 0)
      {
        PovMessageBox ("Only /EDIT and /RENDER may be passed to previous instance", "Commandline processing error") ;
        return (NULL) ;
      }
      if (_stricmp (commandstr, "EDIT") == 0)
      {
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        add_edit_file (filename) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "RENDER") == 0)
      {
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        add_render_file (filename) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "NORESTORE") == 0 || _stricmp (commandstr, "NR") == 0)
      {
        while (*s == ' ')
          s++ ;
        continue ;
      }
      if (_stricmp (commandstr, "INIDIR") == 0)
      {
        // the instance found uses the same settings folder (find_instance): nothing of it is passed on
        if ((s = extract_file (filename, sizeof (filename), s)) == NULL)
          return (filename_too_long (commandstr)) ;
        while (*s == ' ')
          s++ ;
        continue ;
      }
      sprintf (outstr, "Unrecognized command '%s' on commandline", commandstr) ;
      PovMessageBox (outstr, "Commandline processing error") ;
      return (NULL) ;
    }
    if (out == outstr + sizeof (outstr) - 1)
      return (options_too_long (sizeof (outstr) - 1)) ;
    last = *out++ = *s++ ;
  }
  *out = '\0' ;
  return (outstr) ;
}

INT_PTR CALLBACK PovStatusPanelDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);

// ---- round 3 (B6, B7): DPI scaling of the toolbars and the status panel --------------------------------------------

// the toolbar bitmaps are 8-bit pictures with a magenta key: they are enlarged by a whole number only, so every
// source pixel becomes a k x k block and the magenta mask stays exact (175% -> 2, 150% -> 2, 125% -> 1)
int toolbar_image_scale (int dpi)
{
  int k = (dpi + 48) / 96 ;
  return (k < 1 ? 1 : k) ;
}

static HBITMAP enlarge_bitmap (HBITMAP src, int k)
{
  BITMAP      bm ;

  if (k <= 1 || GetObject (src, sizeof (bm), &bm) == 0)
    return (NULL) ;
  HDC screen = GetDC (NULL) ;
  HDC from = CreateCompatibleDC (screen) ;
  HDC to = CreateCompatibleDC (screen) ;
  HBITMAP dst = CreateCompatibleBitmap (screen, bm.bmWidth * k, bm.bmHeight * k) ;
  ReleaseDC (NULL, screen) ;
  if (dst != NULL)
  {
    HGDIOBJ oldFrom = SelectObject (from, src) ;
    HGDIOBJ oldTo = SelectObject (to, dst) ;
    SetStretchBltMode (to, COLORONCOLOR) ;
    StretchBlt (to, 0, 0, bm.bmWidth * k, bm.bmHeight * k, from, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY) ;
    SelectObject (from, oldFrom) ;
    SelectObject (to, oldTo) ;
  }
  DeleteDC (from) ;
  DeleteDC (to) ;
  return (dst) ;
}

// (re)builds a toolbar's image list at k times the bitmaps' size; the old list is destroyed. The button size is set
// too when the toolbar has no buttons yet (create_toolbar); rebuild_toolbar sets it itself.
static HIMAGELIST set_toolbar_images (HWND toolbar, toolbarStruct *tools, int width, int height, int initial, int k, bool buttonSize)
{
  HIMAGELIST  list ;

  if ((list = ImageList_Create (width * k, height * k, (screen_depth < 8 ? ILC_COLOR4 : ILC_COLOR24) | ILC_MASK, 0, initial)) == NULL)
    return (NULL) ;
  for (toolbarStruct *st = tools ; st->text != NULL ; st++)
  {
    HBITMAP hbmp = LoadBitmap (hInstance, MAKEINTRESOURCE (st->resid)) ;
    HBITMAP big = enlarge_bitmap (hbmp, k) ;
    ImageList_AddMasked (list, big != NULL ? big : hbmp, RGB (255, 0, 255)) ;
    if (big != NULL)
      DeleteObject (big) ;
    DeleteObject (hbmp) ;
  }
  SendMessage (toolbar, TB_SETBITMAPSIZE, 0, (LPARAM) MAKELONG (width * k, height * k)) ;
  if (buttonSize)
    SendMessage (toolbar, TB_SETBUTTONSIZE, 0, (LPARAM) MAKELONG (width * k, height * k)) ;
  HIMAGELIST old = (HIMAGELIST) SendMessage (toolbar, TB_SETIMAGELIST, 0, (LPARAM) list) ;
  if (old != NULL && old != list)
    ImageList_Destroy (old) ;
  return (list) ;
}

// B7: a toolbar for another image scale. Found by trial on Windows 11 (comctl32 6): deleting and re-adding the
// buttons, or setting the button size to the picture size, loses the button text for good once the pictures have
// grown; setting only the bitmap size keeps the text and gets the height right, but never narrows the buttons.
// So the bitmap size goes first; then, for a toolbar with the text under the pictures (the main one), the button
// size with the height comctl32 chose and the wider of the picture and the longest label. A list-style toolbar
// (text beside the pictures, the aux one) keeps the width comctl32 gives it: it does not narrow again.
static HIMAGELIST rebuild_toolbar (HWND toolbar, toolbarStruct *tools, int width, int height, int initial, int k, int dpi)
{
  SIZE        size ;
  int         label = 0 ;

  HIMAGELIST list = set_toolbar_images (toolbar, tools, width, height, initial, k, false) ;
  if ((GetWindowLong (toolbar, GWL_STYLE) & TBSTYLE_LIST) == 0)
  {
    HDC hdc = GetDC (toolbar) ;
    HFONT font = (HFONT) SendMessage (toolbar, WM_GETFONT, 0, 0) ;
    HGDIOBJ old = SelectObject (hdc, font != NULL ? font : (HFONT) GetStockObject (DEFAULT_GUI_FONT)) ;
    for (toolbarStruct *st = tools ; st->text != NULL ; st++)
      if (GetTextExtentPoint32 (hdc, st->text, (int) strlen (st->text), &size) && size.cx > label)
        label = size.cx ;
    SelectObject (hdc, old) ;
    ReleaseDC (toolbar, hdc) ;
    label += ScaleForDpi (6, dpi) ;
    LRESULT current = SendMessage (toolbar, TB_GETBUTTONSIZE, 0, 0) ;
    SendMessage (toolbar, TB_SETBUTTONSIZE, 0, (LPARAM) MAKELONG (width * k > label ? width * k : label, HIWORD (current))) ;
  }
  SendMessage (toolbar, TB_AUTOSIZE, 0, 0) ;
  return (list) ;
}

static int band_index (HWND rebar, HWND child)
{
  REBARBANDINFO rb ;
  int           n = (int) SendMessage (rebar, RB_GETBANDCOUNT, 0, 0) ;

  for (int i = 0 ; i < n ; i++)
  {
    rb.cbSize = sizeof (rb) ;
    rb.fMask = RBBIM_CHILD ;
    if (SendMessage (rebar, RB_GETBANDINFO, i, (LPARAM) &rb) && rb.hwndChild == child)
      return (i) ;
  }
  return (-1) ;
}

static void set_band_size (HWND rebar, HWND child, int cx, int cxMin, int cyMin)
{
  REBARBANDINFO rb ;
  int           i = band_index (rebar, child) ;

  if (i < 0)
    return ;
  rb.cbSize = sizeof (rb) ;
  rb.fMask = RBBIM_CHILDSIZE | (cx > 0 ? RBBIM_SIZE : 0) ;
  rb.cx = cx ;
  rb.cxMinChild = cxMin ;
  rb.cyMinChild = cyMin ;
  SendMessage (rebar, RB_SETBANDINFO, i, (LPARAM) &rb) ;
}

// the status panel: a dialog whose rows SetupStatusPanel measures from its font, inside a fixed band
void size_status_panel (int dpi)
{
  if (statuspanel == NULL)
    return ;
  MoveWindow (statuspanel, 0, 0, ScaleForDpi (204, dpi), ScaleForDpi (41, dpi), false) ;
  SetupStatusPanel (statuspanel) ;
}

// B7: everything create_toolbar sized in pixels, again for another DPI (it may run any number of times)
void apply_toolbar_dpi (int dpi)
{
  RECT        rect ;
  HWND        rebar = GetParent (toolbar_window) ;
  int         k = toolbar_image_scale (dpi) ;

  if (toolbar_window == NULL || rebar == NULL)
    return ;
  ToolImages1 = rebuild_toolbar (toolbar_window, maintools, 38, 21, 16, k, dpi) ;
  SendMessage (toolbar_window, TB_GETITEMRECT, MAX_MAIN_TOOLS - 1, (LPARAM) &rect) ;
  set_band_size (rebar, toolbar_window, rect.right + ScaleForDpi (15, dpi), 1, rect.bottom) ;

  size_status_panel (dpi) ;
  set_band_size (rebar, statuspanel, ScaleForDpi (200, dpi), ScaleForDpi (200, dpi), ScaleForDpi (42, dpi)) ;

  if (aux_toolbar_window != NULL)
  {
    ToolImages2 = rebuild_toolbar (aux_toolbar_window, auxtools, 14, 14, 8, k, dpi) ;
    SendMessage (aux_toolbar_window, TB_GETITEMRECT, MAX_AUX_TOOLS - 1, (LPARAM) &rect) ;
    set_band_size (rebar, aux_toolbar_window, 0, 1, rect.bottom) ;
  }
}

HWND create_toolbar (HWND hwndParent)
{
  int                   fontWidth ;
  int                   fontHeight ;
  HDC                   hdc ;
  HWND                  hwnd ;
  RECT                  rect ;
  HFONT                 hFontOld ;
  HFONT                 hParentFont ;
  TBBUTTON              main_tbb [MAX_MAIN_TOOLS] ;
  TBBUTTON              aux_tbb [MAX_AUX_TOOLS] ;
  TBBUTTON              *dt ;
  TEXTMETRIC            tm ;
  toolbarStruct         *st ;
  REBARBANDINFO         rbBand ;

  hParentFont = (HFONT) SendMessage (hwndParent, WM_GETFONT, 0, 0) ;
  hdc = GetDC (hwndParent) ;
  hFontOld = (HFONT) SelectObject (hdc, hParentFont) ;
  GetTextMetrics (hdc, &tm) ;
  SelectObject (hdc, hFontOld) ;
  ReleaseDC (hwndParent, hdc) ;

  fontWidth = tm.tmAveCharWidth ;
  fontHeight = tm.tmHeight ;

  toolbar_combobox_width = fontWidth * 30 ;
  toolbar_cmdline_width = fontWidth * 20 ;

  // Initialize REBARBANDINFO for all rebar bands
  rbBand.cbSize = sizeof (REBARBANDINFO) ;
  rbBand.clrFore = GetSysColor (COLOR_BTNTEXT) ;
  rbBand.clrBack = GetSysColor (COLOR_BTNFACE) ;
  rbBand.hbmBack = LoadBitmap (hInstance, MAKEINTRESOURCE (BMP_REBAR)) ;

  hwnd = CreateWindow (TOOLBARCLASSNAME,
                       "",
                       WS_CHILD | WS_VISIBLE | CCS_TOP | TBSTYLE_TOOLTIPS |
                       TBSTYLE_FLAT | TBSTYLE_TRANSPARENT | WS_CLIPCHILDREN |
                       WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NORESIZE | CCS_ADJUSTABLE,
                       0,
                       0,
                       256,
                       50,
                       hwndParent,
                       NULL,
                       hInstance,
                       NULL) ;
  if (hwnd == NULL)
    return (NULL) ;
  SendMessage (hwnd, TB_BUTTONSTRUCTSIZE, sizeof (TBBUTTON), 0) ;

  // round 3 (B6): the 38 x 21 pictures enlarged by a whole number for the DPI (2 at 175%)
  if ((ToolImages1 = set_toolbar_images (hwnd, maintools, 38, 21, 16, toolbar_image_scale (main_dpi), true)) == NULL)
    return (NULL) ;
  for (dt = main_tbb, st = maintools ; st->text != NULL ; st++, dt++)
  {
    dt->iBitmap = (int) (dt - main_tbb) ;
    dt->iString = SendMessage (hwnd, TB_ADDSTRING, 0, (LPARAM) st->text) ;
    dt->idCommand = st->id ;
    dt->fsState = TBSTATE_ENABLED ;
    dt->fsStyle = st->flags & 0x01 ? TBSTYLE_CHECK : TBSTYLE_BUTTON ;
    dt->fsState = st->flags & 0x02 ? TBSTATE_HIDDEN | TBSTATE_ENABLED : TBSTATE_ENABLED ;
    dt->dwData = 0 ;
  }
  SendMessage (hwnd, TB_ADDBUTTONS, MAX_MAIN_TOOLS, (LPARAM) main_tbb) ;
  SendMessage (hwnd, TB_AUTOSIZE, 0, 0) ;

  rbBand.fMask = RBBIM_COLORS | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE | RBBIM_ID | RBBIM_SIZE ;
  rbBand.fStyle = RBBS_NOVERT | RBBS_CHILDEDGE | RBBS_FIXEDBMP | RBBS_GRIPPERALWAYS ;
  rbBand.hwndChild = hwnd ;
  SendMessage (hwnd, TB_GETITEMRECT, MAX_MAIN_TOOLS - 1, (LPARAM) &rect) ;
  rbBand.cxMinChild = 1 ;
  rbBand.cyMinChild = rect.bottom ;
  rbBand.cx = rect.right + ScaleForDpi (15, main_dpi) ;
  rbBand.wID = 0 ;
  SendMessage (hwndParent, RB_INSERTBAND, (UINT) -1, (LPARAM) (LPREBARBANDINFO) &rbBand) ;

  statuspanel = CreateDialog (hInstance, MAKEINTRESOURCE (IDD_STATUSPANEL), hwnd, PovStatusPanelDialogProc) ;
  rbBand.fMask = RBBIM_COLORS | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE | RBBIM_ID | RBBIM_SIZE ;
  rbBand.fStyle = RBBS_NOVERT | RBBS_CHILDEDGE | RBBS_FIXEDSIZE ;
  rbBand.hwndChild = statuspanel ;
  rbBand.cx = ScaleForDpi (200, main_dpi) ;
  rbBand.cxMinChild = ScaleForDpi (200, main_dpi) ;
  rbBand.cyMinChild = ScaleForDpi (42, main_dpi) ;
  rbBand.wID++;
  SendMessage (hwndParent, RB_INSERTBAND, (UINT) -1, (LPARAM) (LPREBARBANDINFO) &rbBand) ;

  toolbar_combobox = CreateWindow ("COMBOBOX", // WC_COMBOBOXEX,
                                   "",
                                   WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP |
                                   WS_CLIPCHILDREN | WS_CLIPSIBLINGS | CCS_NORESIZE,
                                   0,
                                   0,
                                   toolbar_combobox_width,
                                   fontHeight * 20,
                                   hwndParent,
                                   NULL,
                                   hInstance,
                                   NULL) ;

  SendMessage (toolbar_combobox, WM_SETFONT, (WPARAM) hParentFont, true) ;
  rbBand.fMask = RBBIM_COLORS | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE | RBBIM_ID | RBBIM_SIZE ;
  rbBand.fStyle = RBBS_NOVERT | RBBS_CHILDEDGE | RBBS_FIXEDBMP | RBBS_GRIPPERALWAYS | RBBS_BREAK ;
  rbBand.hwndChild = toolbar_combobox ;
  GetWindowRect (toolbar_combobox, &rect) ;
  rbBand.cx = rect.right - rect.left ;
  rbBand.cxMinChild = rbBand.cx / 2 ;
  rbBand.cyMinChild = rect.bottom - rect.top ;
  rbBand.wID++;
  if (bandWidths[rbBand.wID] > 10)
    rbBand.cx = bandWidths[rbBand.wID] ;
  SendMessage (hwndParent, RB_INSERTBAND, (UINT) -1, (LPARAM) (LPREBARBANDINFO) &rbBand) ;

  toolbar_cmdline = CreateWindowEx (WS_EX_CLIENTEDGE,
                                    "EDIT",
                                    "",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | ES_AUTOHSCROLL,
                                    0,
                                    0,
                                    toolbar_cmdline_width + GetSystemMetrics (SM_CXEDGE) * 2,
                                    fontHeight + GetSystemMetrics (SM_CYEDGE) * 2 + 3,
                                    hwndParent,
                                    NULL,
                                    hInstance,
                                    NULL) ;

  SendMessage (toolbar_cmdline, EM_LIMITTEXT, _MAX_PATH, 0) ;
  SendMessage (toolbar_cmdline, WM_SETFONT, (WPARAM) hParentFont, true) ;
  GetWindowRect (toolbar_cmdline, &rect) ;
  rbBand.fMask = RBBIM_COLORS | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE | RBBIM_ID | RBBIM_SIZE ;
  rbBand.fStyle = RBBS_NOVERT | RBBS_CHILDEDGE | RBBS_FIXEDBMP | RBBS_GRIPPERALWAYS ;
  rbBand.hwndChild = toolbar_cmdline ;
  rbBand.cx = rect.right - rect.left ;
  rbBand.cxMinChild = rbBand.cx / 2 ;
  rbBand.cyMinChild = rect.bottom - rect.top ;
  rbBand.wID++;
  if (bandWidths[rbBand.wID] > 10)
    rbBand.cx = bandWidths[rbBand.wID] ;
  SendMessage (hwndParent, RB_INSERTBAND, (UINT) -1, (LPARAM) &rbBand) ;

  HWND tt ;
  if ((tt = (HWND) SendMessage (hwnd, TB_GETTOOLTIPS, 0, 0)) != NULL)
  {
    // we borrow the toolbar's tooltip rather than create a new one
    TOOLINFO ti ;
    memset (&ti, 0, sizeof (TOOLINFO)) ;
    ti.cbSize = sizeof (TOOLINFO) ;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS ;
    ti.hwnd = hwndParent ;
    ti.uId = (UINT_PTR) toolbar_cmdline ;
    ti.lpszText = "Command line (overrides preset render options)" ;
    SendMessage (tt, TTM_ADDTOOL, 0, (LPARAM) &ti) ;
    ti.uId = (UINT_PTR) toolbar_combobox ;
    ti.lpszText = "Preset render options" ;
    SendMessage (tt, TTM_ADDTOOL, 0, (LPARAM) &ti) ;
  }

  aux_toolbar_window = CreateWindow (TOOLBARCLASSNAME,
                                     "",
                                     WS_CHILD | WS_VISIBLE | CCS_TOP | TBSTYLE_TOOLTIPS |
                                     TBSTYLE_FLAT | TBSTYLE_LIST | TBSTYLE_TRANSPARENT |
                                     WS_CLIPCHILDREN | WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NORESIZE,
                                     0,
                                     0,
                                     256,
                                     50,
                                     hwndParent,
                                     NULL,
                                     hInstance,
                                     NULL) ;
  if (aux_toolbar_window == NULL)
    return (NULL) ;

  SendMessage (aux_toolbar_window, TB_BUTTONSTRUCTSIZE, sizeof (TBBUTTON), 0) ;

  if ((ToolImages2 = set_toolbar_images (aux_toolbar_window, auxtools, 14, 14, 8, toolbar_image_scale (main_dpi), true)) == NULL)
    return (hwnd) ;
  for (dt = aux_tbb, st = auxtools ; st->text != NULL ; st++, dt++)
  {
    dt->iBitmap = (int) (dt - aux_tbb) ;
    dt->iString = SendMessage (aux_toolbar_window, TB_ADDSTRING, 0, (LPARAM) st->text) ;
    dt->idCommand = st->id ;
    dt->fsState = TBSTATE_ENABLED ;
    dt->fsStyle = st->flags & 0x01 ? TBSTYLE_CHECK : TBSTYLE_BUTTON ;
    dt->dwData = 0 ;
  }
  SendMessage (aux_toolbar_window, TB_ADDBUTTONS, MAX_AUX_TOOLS, (LPARAM) aux_tbb) ;
  SendMessage (aux_toolbar_window, TB_AUTOSIZE, 0, 0) ;

  rbBand.fMask = RBBIM_COLORS | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE | RBBIM_ID | RBBIM_SIZE ;
  rbBand.fStyle = RBBS_NOVERT | RBBS_CHILDEDGE | RBBS_FIXEDBMP | RBBS_GRIPPERALWAYS ;
  rbBand.hwndChild = aux_toolbar_window ;
  SendMessage (aux_toolbar_window, TB_GETITEMRECT, MAX_AUX_TOOLS - 1, (LPARAM) &rect) ;
  rbBand.cxMinChild = 1 ;
  rbBand.cyMinChild = rect.bottom ;
  rbBand.cx = rect.right + ScaleForDpi (15, main_dpi) ;
  rbBand.wID++;
  if (bandWidths[rbBand.wID] > 10)
    rbBand.cx = bandWidths[rbBand.wID] ;
  SendMessage (hwndParent, RB_INSERTBAND, (UINT) -1, (LPARAM) (LPREBARBANDINFO) &rbBand) ;

  return (hwnd) ;
}

HWND create_rebar (HWND hwndParent)
{
  HWND                            hwnd ;
  INITCOMMONCONTROLSEX            icex ;

  icex.dwSize = sizeof (INITCOMMONCONTROLSEX) ;
  icex.dwICC = ICC_COOL_CLASSES | ICC_BAR_CLASSES ;
  InitCommonControlsEx (&icex) ;
  hwnd = CreateWindowEx (0L,
                         REBARCLASSNAME,
                         NULL,
                         WS_VISIBLE | WS_BORDER | WS_CHILD | WS_CLIPCHILDREN |
                         /*CCS_NOPARENTALIGN |*/ CCS_NODIVIDER | WS_CLIPSIBLINGS |
                         RBS_VARHEIGHT | RBS_BANDBORDERS | RBS_DBLCLKTOGGLE,
                         0,
                         0,
                         800,
                         128,
                         hwndParent,
                         (HMENU) ID_REBAR,
                         hInstance,
                         NULL) ;
  return (hwnd) ;
}

HWND CreateStatusbar (HWND hwndParent)
{
  HWND                            hwnd ;
  RECT                            rect ;

  hwnd = CreateWindowEx (0L,
                         STATUSCLASSNAME,
                         NULL,
                         WS_CHILD | SBARS_SIZEGRIP | WS_VISIBLE,
                         0,
                         0,
                         0,
                         0,
                         hwndParent,
                         (HMENU) ID_STATUS,
                         hInstance,
                         NULL) ;
  GetClientRect (hwnd, &rect) ;
  statusheight = rect.bottom - rect.top ;

  StatusTooltip = CreateWindowEx(NULL,
                                 TOOLTIPS_CLASS,
                                 NULL,
                                 WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                                 CW_USEDEFAULT,
                                 CW_USEDEFAULT,
                                 CW_USEDEFAULT,
                                 CW_USEDEFAULT,
                                 hwndParent,
                                 NULL,
                                 hInstance,
                                 NULL);
  SetWindowPos(StatusTooltip, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

  memset (&sbToolInfo, 0, sizeof (TOOLINFO)) ;
  sbToolInfo.cbSize = sizeof (TOOLINFO) ;
  sbToolInfo.uFlags = TTF_IDISHWND | TTF_SUBCLASS ;
  sbToolInfo.hwnd = hwndParent ;
  sbToolInfo.uId = (UINT_PTR) hwnd ;
  sbToolInfo.lpszText = LPSTR_TEXTCALLBACK;
  SendMessage (StatusTooltip, TTM_ADDTOOL, 0, (LPARAM) &sbToolInfo) ;

  return (hwnd) ;
}

// should really query the statusbar and get the font size, then
// work out the section sizes from that.
void ResizeStatusBar (HWND hwnd)
{
  int                   parts [] = {0, 0, 0, 0, 0, 0, 0, 0} ;
  int                   i ;
  int                   total = 0 ;
  RECT                  rect ;
  static const int      widths [] = {0, 65, 50, 50, 50, 50, 95, 135} ;    // at 96 DPI
  int                   all = 0 ;

  // round 3 (B6): the part widths are 96-DPI sizes, scaled for the main window's DPI
  for (i = 0 ; i < sizeof (parts) / sizeof (int) ; i++)
    all += ScaleForDpi (widths [i], main_dpi) ;
  GetClientRect (hwnd, &rect) ;
  rect.right -= all ;
  for (i = 0 ; i < sizeof (parts) / sizeof (int) ; i++)
  {
    total += ScaleForDpi (widths [i], main_dpi) ;
    parts [i] = total + rect.right ;
  }
  SendMessage (hwnd, SB_SETPARTS, sizeof (parts) / sizeof (int), (LPARAM) parts) ;
}

bool HandleStatusTooltip(NMHDR *nmh)
{
  int                   parts[32];
  int                   count;
  int                   off;
  int                   len;
  char                  *str;
  char                  *s;
  RECT                  rect ;
  POINT                 pos;
  NMTTDISPINFO          *di;
  std::vector<char>     text;

  switch (nmh->code)
  {
     case TTN_NEEDTEXT :
          di = (NMTTDISPINFO *) nmh;
          if ((count = SendMessage(StatusWindow, SB_GETPARTS, 32, (LPARAM) parts)) == 0)
            return false;
          GetCursorPos (&pos) ;
          GetWindowRect(StatusWindow, &rect);
          if (pos.x < rect.left || pos.x > rect.right)
            return false;
          off = pos.x - rect.left;
          di->hinst = hInstance ;
          di->lpszText = sbToolText;
          sbToolText[0] = '\0';
          for (int i = 0; i < count; i++)
          {
            if (parts[i] == -1 || off < parts[i])
            {
              // the status bar holds text of any length (the warning given when #version is not
              // the first statement of a scene is about 550 characters there), and SB_GETTEXT takes
              // no buffer size, so the buffer is sized from the control. SB_GETTEXTLENGTH counts characters
              // while the copy we receive is in the ANSI code page, where one character can take
              // up to three bytes: hence three times the length, plus room for the terminator and
              // for the fixed offsets used below.
              len = LOWORD (SendMessage (StatusWindow, SB_GETTEXTLENGTH, i, 0)) ;
              text.assign ((size_t) len * 3 + 16, '\0') ;
              str = &text [0] ;
              SendMessage(StatusWindow, SB_GETTEXT, i, (LPARAM) str);
              if (str[0] == '\0')
                return true;
              // sbToolText is a fixed buffer: a longer text is cut short, never written past it
              switch (i)
              {
                case StatusMessage :
                     snprintf(sbToolText, sizeof (sbToolText), "%s", str);
                     break ;

                case StatusMem :
                     snprintf(sbToolText, sizeof (sbToolText), "Current memory usage: %s", str);
                     break ;

                case StatusLine:
                     snprintf(sbToolText, sizeof (sbToolText), "Line: %s", str + 3);
                     break ;

                case StatusCol:
                     snprintf(sbToolText, sizeof (sbToolText), "Column: %s", str + 3);
                     break ;

                case StatusIns:
                     strcpy(sbToolText, str[1] == 'I' ? "Insert mode" : "Overwrite mode");
                     break ;

                case StatusModified:
                     strcpy(sbToolText, "File has been modified");
                     break ;

                case StatusPPS :
                     if ((s = strchr(str, ' ')) == NULL)
                       break;
                     *s = '\0';
                     snprintf(sbToolText, sizeof (sbToolText), "%s Pixels per Second", str);
                     break ;

                case StatusRendertime :
                     snprintf(sbToolText, sizeof (sbToolText), "Elapsed Time: %s", str);
                     break ;
              }
              break;
            }
          }
          return true;
  }
  return false;
}

void say_status_message (int section, const char *message)
{
  char        str [256] = "\t" ;

  switch (section)
  {
    case StatusMessage :
         SendMessage (StatusWindow, SB_SETTEXT, StatusMessage, (LPARAM) message) ;
         break ;

    case StatusMem :
         SendMessage (StatusWindow, SB_SETTEXT, StatusMem, (LPARAM) message) ;
         break ;

    case StatusPPS :
         strncat (str, message, sizeof (str) - strlen (str) - 1) ;
         SendMessage (StatusWindow, SB_SETTEXT, StatusPPS, (LPARAM) str) ;
         break ;

    case StatusRendertime :
         SendMessage (StatusWindow, SB_SETTEXT, StatusRendertime, (LPARAM) message) ;
         break ;
  }
}

}
