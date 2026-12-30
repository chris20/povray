//******************************************************************************
///
/// @file windows/pvengine.cpp
///
/// This file implements Windows specific routines, WinMain, and message loops.
///
/// @author Christopher J. Cason (primary author).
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

/// @file
/// @deprecated Much of this source code (all of pvengine.exe) should be considered on
///             its last legs. The base code was originally written back in early 1995
///             (with some of the code even predating that), and targeted at Win32s under
///             Windows 3.1. An additional constraint was a desire for the code to be
///             able to be compiled on a DEC Alpha under NT for the Alpha using only a
///             'C' compiler, and for it to be able to run with or without the editor.
///
/// @par        With the introduction of VFE in version 3.7, creating a new UI for POVWIN
///             should be a lot less painful as almost all of the bindings with the core
///             POV-Ray renderer have been abstracted into the above class library.

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#if !defined( __BORLANDC__ ) && !defined( __DMC__ ) && !defined( __MINGW32__ )
  #pragma comment(lib, "htmlhelp")
  #pragma comment(lib, "winmm")
#endif

#define _CRT_RAND_S
#define PSAPI_VERSION 1
#pragma comment(lib, "psapi")

#include <windows.h>
#include <htmlhelp.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <mmsystem.h>
#include <commdlg.h>
#include <commctrl.h>
#include <crtdbg.h>
#include <psapi.h>
#include <dbghelp.h>

// #define DEVELOPMENT

#include <cstdlib>
#include <cstdio>
#include <tchar.h>

#include <string>

#include "pvengine.h"
#include "resource.h"
#include "pvdialog.h"
#include "pvqueue.h"
#include "pvoptline.h"
#include "pvpicsettings.h"
#include "pvsections.h"
#include "pvguiext.h"
#include "pvedit.h"
#include "pvdpi.h"
#include "pvfilename.h"
#include "pvfolder.h"
#include "pvabout.h"
#include "pvask.h"
#include "pvplaces.h"
#include "cmedit\msgpane.h"
#include "pvmsgmodel.h"
#include "backend/control/benchmark.h"
#include "pvdisplay.h"
#include "renderpos.h"
#include "pvunderlaygui.h"
#include "pvpicturewin.h"
#include "pvstartupfiles.h"
#include "base/builtinfiles.h"
#include "base/version_build.h"
#include "backend/povray.h"

#ifdef RTR_SUPPORT
#include "rtrsupport.h"
#include "rtrvidcap.h"
#include "vidcapask.h"
#include "pvpermission.h"
#endif

#include "cpuid.h"

#ifdef TRY_OPTIMIZED_NOISE
// TODO - This is a hack; we should get the noise generator choice information via POVMS from the back-end.
#include "core/material/noise.h"
#endif


// this must be the last file included
#include "syspovdebug.h"

typedef HRESULT (CALLBACK* DLLGETVERSIONPROC) (DLLVERSIONINFO *);

#ifndef SM_CMONITORS
#define SM_XVIRTUALSCREEN       76
#define SM_YVIRTUALSCREEN       77
#define SM_CXVIRTUALSCREEN      78
#define SM_CYVIRTUALSCREEN      79
#define SM_CMONITORS            80
#endif

#ifndef PROCESS_MODE_BACKGROUND_BEGIN
#define PROCESS_MODE_BACKGROUND_BEGIN     0x00100000
#define PROCESS_MODE_BACKGROUND_END       0x00200000
#endif

#define CONFIRM_STOP_THRESHOLD 900

typedef BOOL (WINAPI *MINIDUMPWRITEDUMP)(HANDLE hProcess, DWORD dwPid, HANDLE hFile, MINIDUMP_TYPE DumpType,
                                         CONST PMINIDUMP_EXCEPTION_INFORMATION ExceptionParam,
                                         CONST PMINIDUMP_USER_STREAM_INFORMATION UserStreamParam,
                                         CONST PMINIDUMP_CALLBACK_INFORMATION CallbackParam
                                         );

char *WriteDump(struct _EXCEPTION_POINTERS *pExceptionInfo, bool full, long timestamp);

namespace pov_frontend
{
  extern shared_ptr<Display> gDisplay;
}

using namespace pov;
using namespace pov_frontend;

void GenerateDumpMeta(bool brief);

namespace povwin
{

using std::map;
using std::set;
using std::pair;

typedef struct
{
  int         id ;
  HWND        hwnd ;
  SIZE        size ;
} StatusPanelItem ;

bool                    rendering ;
bool                    stop_rendering ;
bool                    rendersleep ;
bool                    render_cooperate = false ;
bool                    InFrontend = false ;
bool                    ErrorNotified ;
bool                    ErrorOccurred ;
bool                    HideRenderWithMain ;
bool                    UseAlpha;
bool                    IsExpired;
bool                    BackendFailedFlag = false;
bool                    PreventSleep = true;
char                    DumpMeta[65536];
string                  ErrorMessage ;
string                  ErrorFilename ;
unsigned                ErrorLine ;
unsigned                ErrorCol ;
unsigned                render_priority = CM_RENDERPRIORITY_NORMAL ;
unsigned                renderwin_8bits ;

extern int              renderwin_xoffset ;
extern int              renderwin_yoffset ;
extern int              renderwin_left ;
extern int              renderwin_top ;
extern char             PovLegacyRenderWinClass [] ;
extern unsigned         renderwin_max_width ;
extern unsigned         renderwin_max_height ;
extern unsigned         renderwin_flags ;
extern bool             MakeRenderwinActive ;

int                     render_bitmap_depth ;
unsigned                render_width ;
unsigned                render_height ;

int                     alert_sound ;
int                     run_count ;
int                     render_anim_count ;
int                     argc ;
int                     io_restrictions ;
int                     tb_combo_sel ;
int                     povray_return_code ;
int                     PerformanceScale = 1 ;
int                     seconds_for_last_line = -1 ;
int                     delay_next_status ;
int                     screen_origin_x ;
int                     screen_origin_y ;
int                     virtual_screen_width ;
int                     virtual_screen_height ;
int                     LastRenderPercentage ;
int                     renderwin_transparency ;
int                     cb_expect_selchange ;
char                    command_line [_MAX_PATH * 3] ;
char                    old_command_line [_MAX_PATH * 3] ;
char                    *argv [MAX_ARGV] ;
char                    source_file_name [_MAX_PATH] ;
char                    modulePath [_MAX_PATH] ;
char                    engineHelpPath [_MAX_PATH] ;
char                    lastRenderName [_MAX_PATH] ;
char                    lastRenderPath [_MAX_PATH] ;
char                    lastQueuePath [_MAX_PATH] ;
char                    lastSecondaryIniFilePath [_MAX_PATH] ;
char                    DefaultRenderIniFileName [_MAX_PATH] ;
char                    SecondaryRenderIniFileName [_MAX_PATH] ;
char                    SecondaryRenderIniFileSection [SectionNameSize] ;
char                    EngineIniFileName[_MAX_PATH] ;
char                    BinariesPath [_MAX_PATH] ;
char                    DocumentsPath [_MAX_PATH] ;
char                    SettingsPath [_MAX_PATH] ;      // the folder of pvengine.ini and the other settings files
bool                    SettingsDirGiven ;              // /INIDIR: SettingsPath was given on the command line
char                    UserSettingsRoot [_MAX_PATH] ;  // <user folder>\.povray\ when the settings are in it, else empty
char                    ToolIniFileName [_MAX_PATH] ;
char                    tool_commands [MAX_TOOLCMD] [MAX_TOOLCMDTEXT] ;
char                    tool_help [MAX_TOOLCMD] [MAX_TOOLHELPTEXT] ;
char                    requested_render_file [_MAX_PATH] ;
char                    RegionStr [128] ;
char                    TempRegionStr [128] ;
char                    demo_file_name [_MAX_PATH] ;
char                    demo_ini_name [_MAX_PATH] ;
char                    status_buffer [1024] ;
char                    render_complete_sound [_MAX_PATH] ;
char                    parse_error_sound [_MAX_PATH] ;
char                    render_error_sound [_MAX_PATH] ;
char                    FontPath [_MAX_PATH] ;
bool                    render_complete_sound_enabled ;
bool                    parse_error_sound_enabled  ;
bool                    render_error_sound_enabled ;
bool                    alert_on_completion ;
bool                    IsW95UserInterface = true;
bool                    IsW98 ;
bool                    IsWNT ;
bool                    IsW2k ;
bool                    IsWXP ;
bool                    IsVista ;
bool                    running_demo ;
bool                    running_benchmark ;
bool                    benchmark_multithread ;
bool                    no_shellout_wait ;
bool                    debugging ;
bool                    render_lock_up ;
bool                    RenderwinIsChild = true ;
static bool             MainSizeMove ;              // the user is moving or sizing the main window
bool                    demo_mode ;
bool                    benchmark_mode;
bool                    ignore_auto_ini ;
bool                    newVersion ;
bool                    exit_after_render ;
bool                    system_noactive ;
bool                    one_instance = true ;
bool                    run_renderer ;
bool                    use_toolbar = true ;
bool                    use_tooltips = true ;
bool                    resizing ;
unsigned                drop_choice = dcOpenInEditor ;      // what happens to a scene that is dropped on the window (dcXxx)
bool                    restore_command_line ;
bool                    render_requested ;
bool                    render_auto_close ;
bool                    noexec ;
bool                    ExtensionsEnabled = true ;
bool                    use_taskbar = true ;
bool                    main_window_hidden ;
bool                    NoRestore ;
bool                    IsComCtl5 = false ;
bool                    IsComCtl6 = false ;
bool                    allow_rw_source ;
bool                    no_shell_outs = true ;
bool                    hide_newuser_help ;
bool                    info_render_complete = false ;
bool                    no_status_output = false ;
bool                    temp_render_region = false ;
bool                    rendering_insert_menu = false ;
bool                    was_insert_render = false ;
bool                    rendering_animation = false ;
bool                    preserve_bitmap = false ;
bool                    first_frame = false ;
bool                    check_new_version ;
bool                    check_news ;
bool                    send_system_info ;
bool                    homeInferred = false ;          // the registry names no installation of this version (not read with /INIDIR)
bool                    newVersionPending = false;      // this is the first start of a new version, but it has something to render
bool                    output_to_file ;
bool                    UpdateCheckDone = false ;
bool                    AutoAppendPaths ;
HWND                    toolbar_window ;
HWND                    aux_toolbar_window ;
HWND                    window_list [MAX_WINDOWS] ;
HWND                    toolbar_combobox ;
HWND                    rebar_window ;
HWND                    StatusWindow ;
HWND                    StatusTooltip ;
HWND                    toolbar_cmdline ;
HWND                    tab_window ;
HICON                   ourIcon ;
HICON                   renderIcon ;
HANDLE                  hMainThread ;
string                  InputFileName ;
time_t                  SecondCountStart ;
time_t                  quit ;
HBITMAP                 hBmpRendering ;
HBITMAP                 hBmpIcon ;
__int64                 PerformanceFrequency ;
__int64                 PerformanceCounter1 ;
__int64                 PerformanceCounter2 ;
__int64                 KernelTimeStart ;
__int64                 KernelTimeEnd ;
__int64                 UserTimeStart ;
__int64                 UserTimeEnd ;
__int64                 KernelTimeTotal ;
__int64                 UserTimeTotal ;
__int64                 CPUTimeTotal ;
clock_t                 ClockTimeStart ;
clock_t                 ClockTimeEnd ;
clock_t                 ClockTimeTotal ;
clock_t                 SleepTimeStart ;
clock_t                 SleepTimeEnd ;
clock_t                 SleepTimeTotal ;
unsigned                class_registered = 0 ;
unsigned                currentX = 0 ;
unsigned                currentY = 0 ;
unsigned                screen_width ;
unsigned                screen_height ;
unsigned                screen_depth ;
unsigned                seconds = 0 ;
unsigned                toolheight = 0 ;
unsigned                statusheight = 0 ;
int                     system_dpi = 96 ;       // the system DPI (96 while the process is DPI-unaware)
int                     main_dpi = 96 ;         // the DPI the main window's own pixel sizes are scaled for
unsigned                on_completion = CM_COMPLETION_NOTHING ;
unsigned                window_count = 0 ;
unsigned                ThreadCount = 2 ;
unsigned                NumberOfCPUs ;
HPALETTE                hPalApp ;
HPALETTE                hPalBitmap ;
HINSTANCE               hInstance ;
HH_AKLINK               hh_aklink ;
OSVERSIONINFO           version_info ;
StatusPanelItem         StatusPanelItems [IDC_STATUS_ID_LAST + 1] ;

// key is the name of an included file (all lower case).
// content is the name of the most recent rendered file that caused it to be included.
map<string, string>     IncludeToSourceMap;
map<string, bool>       IncludeAlternateDecisionMap;

char                    dir [_MAX_PATH] ;
unsigned                auto_render = true ;
bool                    QueueDue ;                  // the timer asks the main loop to look whether a file of the queue can start
unsigned                timer_id ;
unsigned                timer_ticks;

unsigned                panel_size ;

char                    PovMainWinClass [] = CLASSNAMEPREFIX "MainWinClass" ;
unsigned                mainwin_xpos ;
unsigned                mainwin_ypos ;
HWND                    main_window ;
HWND                    message_window ;
WINDOWPLACEMENT         mainwin_placement ;

HWND                    statuspanel ;

char                    PovMessageWinClass [] = CLASSNAMEPREFIX "MessageWinClass" ;

// The registry key of the earlier version whose settings the user took over at this start ("v3.7", say), then NULL;
// only NULL when nothing was taken over. The editor may bring its own settings from that key once (pvedit.cpp).
const char              *TakenOverVersions [2] = { NULL, NULL } ;
std::vector<std::string> TakenOverFolders ;           // that version's folders, as its registry key names them

bool handle_main_command (WPARAM wParam, LPARAM lParam) ;
static void update_pane_edit_menu (void) ;
void SetStatusPanelItemText (int id, LPCSTR format, ...) ;
void ShowAboutBox (void);
static void ShowLicense (HWND owner) ;

extern int              listbox_xchar ;
extern int              listbox_ychar ;
extern int              EditFileCount ;
extern int              message_output_x ;
extern char             *EditFiles [] ;
extern bool             ListenMode ;
extern bool             MenuBarDraw ;
extern bool             TrackMem;
extern __int64          PeakMem;
extern HFONT            tab_font ;
extern HMENU            hMenuBar ;
extern HMENU            hMainMenu ;
extern HMENU            hPopupMenus ;
extern HMENU            hVidcapMenu ;

// the editor's key map binds these main-window commands (pvedit.h) by number
static_assert (HOST_CM_TOOLBARCMDLINE == CM_TOOLBARCMDLINE && HOST_CM_FILEQUEUE == CM_FILEQUEUE &&
               HOST_CM_FILERENDER == CM_FILERENDER && HOST_CM_STOPRENDER == CM_STOPRENDER && HOST_CM_STARTRENDER == CM_STARTRENDER &&
               HOST_CM_HELPABOUT == CM_HELPABOUT && HOST_CM_HELPLOOKUP == CM_HELPLOOKUP &&
               HOST_CM_SOURCEFILE == CM_SOURCEFILE && HOST_CM_PREVWINDOW == CM_PREVWINDOW &&
               HOST_CM_NEXTWINDOW == CM_NEXTWINDOW && HOST_CM_SHOWMAINWINDOW == CM_SHOWMAINWINDOW &&
               HOST_CM_RENDERPEEK == CM_RENDERPEEK,
               "pvedit.h's HOST_CM_* ids must be resource.h's") ;

#define MAX_INSERT_MENU_SECTIONS  8192

std::string selectedNoiseFunc;

typedef std::vector<int> InsMenuSecList;

int                     InsertMenuSection;
bool                    StartInsertRender;
InsMenuSecList          InsertMenuSections;

string StripFilePath (const string& str)
{
  string::size_type pos  = str.find_last_of ("\\/") ;
  if (pos == string::npos)
    return (str) ;
  return string (str, pos + 1) ;
}

bool StripPathComponent (char *path, int number)
{
  if (number > 1)
    if (!StripPathComponent (path, number - 1))
      return (false) ;
  char *s = path + strlen (path) - 1 ;
  if (isPathSeparator(*s))
    *s-- = '\0' ;
  while (s > path && !isPathSeparator(*s))
    s-- ;
  *s = '\0' ;
  return (path [0] != '\0') ;
}

void debug_output (const char *format, ...)
{
  char                  str [2048] ;
  va_list               arg_ptr ;
  FILE                  *f ;

  if (format == NULL)
  {
    _unlink ("c:\\temp\\povdebug.txt") ;
    return ;
  }

  va_start (arg_ptr, format) ;
  vsprintf (str, format, arg_ptr) ;
  va_end (arg_ptr) ;
  OutputDebugString (str) ;

  if ((f = fopen ("c:\\temp\\povdebug.txt", "a+t")) != NULL)
  {
    fprintf (f, sizeof(time_t) == 4 ? "%u: %s" : "%I64u: %s", time (NULL), str) ;

    fclose (f) ;
  }
}

// this function is declared in syspovconfig.h ... use pov::WIN32_DEBUG_OUTPUT() from
// anywhere in the POV-Ray source, core or otherwise
void WIN32_DEBUG_OUTPUT (const char *format,...)
{
  char                  str [2048] ;
  va_list               arg_ptr ;

  sprintf (str, "%5d ", GetCurrentThreadId());
  va_start (arg_ptr, format) ;
  vsprintf (str + 6, format, arg_ptr) ;
  va_end (arg_ptr) ;
  OutputDebugString (str) ;
}

// this function is declared in syspovconfig.h ... use pov::WIN32_DEBUG_FILE_OUTPUT() from
// anywhere in the POV-Ray source, core or otherwise. it's also thread-safe.
void WIN32_DEBUG_FILE_OUTPUT (const char *format,...)
{
  va_list               arg_ptr ;
  static FILE           *f ;
  static boost::mutex   mtx;

  if (format == NULL)
  {
    if (f != NULL)
    {
      fclose (f) ;
      f = NULL ;
    }
    return ;
  }

  if (f == NULL)
  {
    f = fopen ("c:\\temp\\povdebug.txt", "at") ;
    if (f == NULL)
      return ;
  }

  boost::mutex::scoped_lock l(mtx);
  fprintf (f, "%u [%d]: ", GetTickCount (), GetCurrentThreadId ()) ;
  va_start (arg_ptr, format) ;
  vfprintf (f, format, arg_ptr) ;
  va_end (arg_ptr) ;
  fflush (f);
}

void SetCaption (LPCSTR str)
{
  char        buffer [1024] ;
  static char lastStr [1024] ;
  vfeSession& Session (GetSession());

  if (str != NULL)
    strcpy (lastStr, str) ;
  else
    str = lastStr ;

  if (Session.BackendFailed())
  {
    SetWindowText (main_window, "Backend Failed") ;
    return;
  }

#ifndef DEVELOPMENT
  if (Session.GetBackendState() == kRendering && InputFileName.size () > 0)
  {
    string filename = StripFilePath (InputFileName) ;
    if (strstr (str, filename.c_str ()) != NULL)
    {
      // if the filename is in the caption already, we're probably rendering
      // the current editor file (exception: if a file with the same name but
      // a different path is being viewed).
      sprintf (buffer, "%s [%s %d%%]", str, Session.GetBackendStateName(), Session.GetPercentComplete()) ;
    }
    else
    {
      // the render file name is not in the caption: in that case we are
      // probably viewing another file or the message window.
      sprintf (buffer, "%s [Rendering %s: %d%%]", str, filename.c_str (), Session.GetPercentComplete()) ;
    }
  }
  else
    sprintf (buffer, "%s [%s]", str, Session.GetBackendStateName ()) ;
  SetWindowText (main_window, buffer) ;
#else
  if (Session.GetBackendState() == kRendering && InputFileName.size () > 0)
  {
    string filename = StripFilePath (InputFileName) ;
    if (strstr (str, filename.c_str ()) != NULL)
    {
      // if the filename is in the caption already, we're probably rendering
      // the current editor file (exception: if a file with the same name but
      // a different path is being viewed).
      sprintf (buffer, CAPTIONPREFIX " %s [%s %d%%]", str, Session.GetBackendStateName(), Session.GetPercentComplete()) ;
    }
    else
    {
      // the render file name is not in the caption: in that case we are
      // probably viewing another file or the message window.
      sprintf (buffer, CAPTIONPREFIX " %s [Rendering %s:%d%%]", str, filename.c_str (), Session.GetPercentComplete()) ;
    }
  }
  else
    sprintf (buffer, CAPTIONPREFIX " %s [%s]", str, Session.GetBackendStateName()) ;
  SetWindowText (main_window, buffer) ;
#endif
}

// returned value is in microseconds
__int64 GetCPUTime (bool Kernel = true, bool User = true)
{
  __int64     kt ;
  __int64     ut ;
  __int64     total = 0 ;
  FILETIME    ct ;
  FILETIME    et ;

  if (IsWNT)
  {
    if (!GetProcessTimes (GetCurrentProcess (), &ct, &et, (FILETIME *) &kt, (FILETIME *) &ut))
    {
      assert (false) ;
      return (0) ;
    }
    if (Kernel)
      total += kt ;
    if (User)
      total += ut ;
    return (total / 10) ;
  }
  else
  {
    // have to simulate the results for now
    // TODO: handle pause time
    ut = clock () ;
    if (User)
      total += ut * 1000 ;
    return (total) ;
  }
}

char *PPS_String (unsigned pixels, unsigned renderseconds)
{
  static char str [128] ;

  if (rendersleep)
    return ("PAUSED") ;

  if (renderseconds == 0)
    return ("??? PPS") ;

  if (pixels / renderseconds < 5)
  {
    if (pixels * 60 / renderseconds < 5)
      sprintf (str, "%u PPH", pixels * 3600 / renderseconds) ;
    else
      sprintf (str, "%u PPM", pixels * 60 / renderseconds) ;
  }
  else
    sprintf (str, "%u PPS", pixels / renderseconds) ;
  return (str) ;
}

// with how many threads the benchmark runs: all of them, or one
static unsigned benchmark_threads (void)
{
  return (benchmark_mode || benchmark_multithread ? ThreadCount : 1) ;
}

void PrintRenderTimes (int Finished, int NormalCompletion)
{
  int         PixelsRendered = GetSession().GetPixelsRendered();
  unsigned    STT = SleepTimeTotal ;

  if (rendersleep)
  {
    SleepTimeEnd = clock () ;
    if (Finished)
    {
      SleepTimeTotal += SleepTimeEnd - SleepTimeStart ;
      STT = SleepTimeTotal ;
      rendersleep = false ;
    }
    else
      STT += SleepTimeEnd - SleepTimeStart ;
  }
  KernelTimeEnd = GetCPUTime (true, false) ;
  UserTimeEnd = GetCPUTime (false, true) ;
  KernelTimeTotal = KernelTimeEnd - KernelTimeStart ;
  UserTimeTotal = UserTimeEnd - UserTimeStart ;
  CPUTimeTotal = UserTimeTotal + KernelTimeTotal ;
  ClockTimeEnd = clock () ;
  ClockTimeTotal = ClockTimeEnd - ClockTimeStart - STT ;
  if (ClockTimeTotal >= CLOCKS_PER_SEC)
    status_printf (StatusPPS, PPS_String (PixelsRendered, ClockTimeTotal / CLOCKS_PER_SEC)) ;
  say_status_message (StatusRendertime, get_elapsed_time (ClockTimeTotal / CLOCKS_PER_SEC)) ;
  if (IsWNT != 0 && Finished != 0)
  {
    message_printf ("CPU time used: kernel %.02f seconds, user %.02f seconds, total %.02f seconds.\n",
                     KernelTimeTotal / 1000000.0, UserTimeTotal / 1000000.0, CPUTimeTotal / 1000000.0) ;
    message_printf ("Elapsed time %.02f seconds", (double) ClockTimeTotal / CLOCKS_PER_SEC) ;
    if (NumberOfCPUs > 1 && ThreadCount > 1)
    {
      POV_ULONG cputotal = CPUTimeTotal * CLOCKS_PER_SEC / 1000000 ;
      if (cputotal > ClockTimeTotal * 10 / 9)
        message_printf (", CPU vs elapsed time ratio %.02f", (double) cputotal / ClockTimeTotal) ;
    }
    message_printf (".\n") ;
    if (PixelsRendered > 0 && CPUTimeTotal > 0 && NormalCompletion)
    {
      message_printf ("Render averaged %.02f PPS (%.02f PPS CPU time) over %u pixels.\n",
        (double) PixelsRendered * CLOCKS_PER_SEC / ClockTimeTotal, (double) PixelsRendered * 1000000 / CPUTimeTotal, PixelsRendered) ;
      message_printf ("----------------------------------------------------------------------------\n") ;
#ifndef _DEBUG
      char str [2048] ;
      if (running_benchmark)
      {
        char *s = str;
        s += sprintf(str, "CPU time used: kernel %.02f seconds, user %.02f seconds, total %.02f seconds.\n",
          KernelTimeTotal / 1000000.0, UserTimeTotal / 1000000.0, CPUTimeTotal / 1000000.0) ;
        s += sprintf(s, "Elapsed time %.02f seconds", (double) ClockTimeTotal / CLOCKS_PER_SEC) ;
        if (NumberOfCPUs > 1 && ThreadCount > 1)
        {
          POV_ULONG cputotal = CPUTimeTotal * CLOCKS_PER_SEC / 1000000 ;
          if (cputotal > ClockTimeTotal * 10 / 9)
            s += sprintf(s, ", CPU vs elapsed time ratio %.02f", (double) cputotal / ClockTimeTotal) ;
        }
        s += sprintf(s, ".\n") ;
        s += sprintf (s, "Render averaged %.02f PPS (%.02f PPS CPU time) over %u pixels using %u thread(s).\n",
          (double) PixelsRendered * CLOCKS_PER_SEC / ClockTimeTotal, (double) PixelsRendered * 1000000 / CPUTimeTotal, PixelsRendered, benchmark_threads ()) ;
        copy_text_to_clipboard(str);
        if (benchmark_mode)
        {
          // special case: we are running the benchmark because of a command-line request.
          char fn[_MAX_PATH];
          char ts[256];
          time_t t = time(NULL);

          strftime(ts, sizeof(ts), "%Y%m%d.%H%M%S", gmtime(&t));
          sprintf(fn, "%sbenchmark-%s.txt", DocumentsPath, ts);
          FILE *f = fopen(fn, "wt");
          if (f != NULL)
          {
            int n = Get_Benchmark_Version();

            fprintf(f, "%s", str);
            strftime(str, sizeof(str), "%#c", gmtime(&t));
            fprintf(f, "\nRender of benchmark version %x.%02x completed at %s UTC.\n", n / 256, n % 256, str);
            fprintf(f, "----------------------------------------------------------------------------\n");
            GenerateDumpMeta(true);
            fwrite(DumpMeta, strlen(DumpMeta), 1, f);
            fprintf(f, "povversion=%s\n", POV_RAY_SOURCE_VERSION) ;
            fprintf(f, "compilerversion=%s\n", POV_COMPILER_VER) ;
            fprintf(f, "platformversion=%s\n", POVRAY_PLATFORM_NAME) ;
#ifdef TRY_OPTIMIZED_NOISE
            fprintf(f, "noisefunctions=%s\n", selectedNoiseFunc.c_str()) ;
#endif // TRY_OPTIMIZED_NOISE
            fclose(f);
          }
        }
        else
        {
          strcat(str, "\nThese results have been placed in the clipboard.\n");
          MessageBox (main_window, str, "Benchmark Complete.", MB_OK) ;
        }
      }
#endif
    }
    else
      message_printf ("----------------------------------------------------------------------------\n") ;
  }
}

bool OkToStopRendering (void)
{
  if (GetSession().BackendFailed())
    return (true);
  if (time (NULL) - SecondCountStart < CONFIRM_STOP_THRESHOLD)
    return (true) ;
  if (GetSession().GetRealTimeRaytracing() == true)
    return (true);
  if (MessageBox (main_window, "You've been running this render for quite a while - really cancel ?", "Stop rendering ?", MB_ICONQUESTION | MB_YESNO) == IDYES)
    return (true) ;
  return (false) ;
}

void menuhelp (UINT idCommand)
{
  switch (idCommand)
  {
    case CM_FILEMENUHELP :
         hh_aklink.pszKeywords = "File Menu" ;
         break ;

    case CM_EDITMENUHELP :
         hh_aklink.pszKeywords = "Edit Menu" ;
         break ;

    case CM_SEARCHMENUHELP :
         hh_aklink.pszKeywords = "Search Menu" ;
         break ;

    case CM_TEXTMENUHELP :
         hh_aklink.pszKeywords = "Text Menu" ;
         break ;

    case CM_EDITORMENUHELP :
         hh_aklink.pszKeywords = "Editor Menu" ;
         break ;

    case CM_RENDERMENUHELP :
         hh_aklink.pszKeywords = "Render Menu" ;
         break ;

    case CM_OPTIONSMENUHELP :
         hh_aklink.pszKeywords = "Options Menu" ;
         break ;

    case CM_TOOLSMENUHELP :
         hh_aklink.pszKeywords = "Tools Menu" ;
         break ;

    case CM_WINDOWMENUHELP :
         hh_aklink.pszKeywords = "Window Menu" ;
         break ;

    case CM_RENDERWINMENUHELP :
         hh_aklink.pszKeywords = "Render Window Menu" ;
         break ;

    default :
         hh_aklink.pszKeywords = NULL ;
         break ;
  }
  if (hh_aklink.pszKeywords != NULL)
    HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
}

// example taken from MSDN documentation
DWORD GetDllVersion (LPCTSTR lpszDllName)
{
  HINSTANCE hinstDll;
  DWORD dwVersion = 0;

  hinstDll = LoadLibrary(lpszDllName) ;

  if (hinstDll)
  {
    DLLGETVERSIONPROC pDllGetVersion;

    pDllGetVersion = (DLLGETVERSIONPROC) GetProcAddress (hinstDll, "DllGetVersion");

    if (pDllGetVersion)
    {
      DLLVERSIONINFO dvi;
      HRESULT hr;

      ZeroMemory(&dvi, sizeof (dvi));
      dvi.cbSize = sizeof (dvi);

      hr = (*pDllGetVersion) (&dvi);

      if (SUCCEEDED (hr))
        dwVersion = MAKELONG (dvi.dwMajorVersion, dvi.dwMinorVersion);
    }

    FreeLibrary (hinstDll);
  }
  return dwVersion;
}

void getvars (ExternalVarStruct *v)
{
  int                   queued = TheFileQueue.Count () < OLD_MAX_QUEUE ? TheFileQueue.Count () : OLD_MAX_QUEUE ;

  strcpy (v->command_line, command_line) ;
  strcpy (v->source_file_name, source_file_name) ;
  strcpy (v->lastRenderName, lastRenderName) ;
  strcpy (v->lastRenderPath, lastRenderPath) ;
  strcpy (v->lastQueuePath, lastQueuePath) ;
  strcpy (v->lastSecondaryIniFilePath, lastSecondaryIniFilePath) ;
  strcpy (v->DefaultRenderIniFileName, DefaultRenderIniFileName) ;
  strcpy (v->SecondaryRenderIniFileName, SecondaryRenderIniFileName) ;
  lstrcpyn (v->SecondaryRenderIniFileSection, SecondaryRenderIniFileSection, sizeof (v->SecondaryRenderIniFileSection)) ;      // (a smaller field)
  strcpy (v->ourPath, modulePath) ;
  strcpy (v->engineHelpPath, engineHelpPath) ;
  strcpy (v->rendererHelpPath, "") ;
  strcpy (v->BinariesPath, BinariesPath) ;
  strcpy (v->EngineIniFileName, EngineIniFileName) ;
  strcpy (v->ToolIniFileName, ToolIniFileName) ;
  memset (v->queued_files, 0, sizeof (v->queued_files)) ;
  for (int i = 0 ; i < queued ; i++)
    strncpy (v->queued_files [i], TheFileQueue.File (i).c_str (), sizeof (v->queued_files [i]) - 1) ;
  v->loadRerun = false ;
  v->continueRerun = false ;
  v->povray_return_code = povray_return_code ;
  v->rendering = rendering ;
  v->IsWin32 = true ;
  v->IsW95UserInterface = IsW95UserInterface ;
  v->running_demo = running_demo ;
  v->debugging = debugging ;
  v->isMaxiMinimized = false ;
  v->newVersion = newVersion ;
  v->use_threads = true ;
  v->use_toolbar = use_toolbar ;
  v->use_tooltips = use_tooltips ;
  v->use_editors = TRUE ;           // the editor is always present; the field stays for the extension ABI
  v->drop_to_editor = drop_choice == dcOpenInEditor ;
  v->rendersleep = rendersleep ;
  v->ExtensionsEnabled = ExtensionsEnabled ;
  v->queued_file_count = queued ;
  v->auto_render = auto_render ;
}

void setvars (ExternalVarStruct *v)
{
  strncpy (command_line, v->command_line, sizeof (command_line) - 1) ;
  SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
  strncpy (source_file_name, v->source_file_name, sizeof (source_file_name) - 1) ;
  strncpy (lastRenderName, v->lastRenderName, sizeof (lastRenderName) - 1) ;
  strncpy (lastRenderPath, v->lastRenderPath, sizeof (lastRenderPath) - 1) ;
  strncpy (lastQueuePath, v->lastQueuePath, sizeof (lastQueuePath) - 1) ;
  strncpy (lastSecondaryIniFilePath, v->lastSecondaryIniFilePath, sizeof (lastSecondaryIniFilePath) - 1) ;
  strncpy (DefaultRenderIniFileName, v->DefaultRenderIniFileName, sizeof (DefaultRenderIniFileName) - 1) ;
  strncpy (SecondaryRenderIniFileName, v->SecondaryRenderIniFileName, sizeof (SecondaryRenderIniFileName) - 1) ;
  // the field has less room than a name can need: one that comes back as it was given stays whole
  if (strncmp (SecondaryRenderIniFileSection, v->SecondaryRenderIniFileSection, sizeof (v->SecondaryRenderIniFileSection) - 1) != 0)
    lstrcpyn (SecondaryRenderIniFileSection, v->SecondaryRenderIniFileSection, sizeof (v->SecondaryRenderIniFileSection)) ;
}

bool HaveWin95OrLater (void)
{
  return (version_info.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS) ;
}

bool HaveWin98OrLater (void)
{
  if (version_info.dwPlatformId != VER_PLATFORM_WIN32_WINDOWS)
    return (false) ;
  if (version_info.dwMajorVersion < 4)
    return (false) ;
  if (version_info.dwMajorVersion > 4)
    return (true) ;
  return (version_info.dwMinorVersion > 0) ;
}

bool HaveNT4OrLater (void)
{
  return (version_info.dwPlatformId == VER_PLATFORM_WIN32_NT && version_info.dwMajorVersion >= 4) ;
}

bool HaveWin2kOrLater (void)
{
  return (version_info.dwPlatformId == VER_PLATFORM_WIN32_NT && version_info.dwMajorVersion >= 5) ;
}

bool HaveWinXPOrLater (void)
{
  if (version_info.dwPlatformId != VER_PLATFORM_WIN32_NT || version_info.dwMajorVersion < 5)
    return (false) ;
  return (version_info.dwMajorVersion > 5 || (version_info.dwMajorVersion == 5 && version_info.dwMinorVersion > 0)) ;
}

bool HaveVistaOrLater (void)
{
  return version_info.dwPlatformId == VER_PLATFORM_WIN32_NT && version_info.dwMajorVersion > 5;
}

void set_render_priority (unsigned priority)
{
  switch (priority)
  {
    case CM_RENDERPRIORITY_BACKGROUND :
         SetPriorityClass (GetCurrentProcess(), PROCESS_MODE_BACKGROUND_BEGIN) ;
         break ;

    case CM_RENDERPRIORITY_LOW :
         if (IsVista)
           SetPriorityClass (GetCurrentProcess(), PROCESS_MODE_BACKGROUND_END);
         SetPriorityClass (GetCurrentProcess(), IDLE_PRIORITY_CLASS) ;
         break ;

    case CM_RENDERPRIORITY_NORMAL :
         if (IsVista)
           SetPriorityClass (GetCurrentProcess(), PROCESS_MODE_BACKGROUND_END);
         SetPriorityClass (GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS) ;
         break ;

    case CM_RENDERPRIORITY_HIGH :
         if (IsVista)
           SetPriorityClass (GetCurrentProcess(), PROCESS_MODE_BACKGROUND_END);
         SetPriorityClass (GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS) ;
         break ;
  }
}

// finds fist separator character in a path
char *findFirstPathSeparator (char *s)
{
  size_t  pos = strcspn(s, "\\/");

  return pos >= strlen(s) ? NULL : s + pos;
}

// finds last separator character in a path
char *findLastPathSeparator (char *s)
{
  char    *s1 = strrchr (s, '\\');
  char    *s2 = strrchr (s1 ? s1 : s, '/');

  return s2 ? s2 : s1;
}

// append separator character to a path, if not present already
// does not append to empty strings.
// does append to solitary drive letters; this isn't quite legit but as we don't
// support the use of drive references without a path (i.e. references that rely
// on the uniquely-DOS/Windows concept of a CWD for *each* mounted device), it
// doesn't really matter.
void appendPathSeparator (char *str)
{
  if (str[0] != '\0') // only append to non-empty strings
    if (!hasTrailingPathSeparator(str))
      strcat(str, "\\");
}

// tests if path has trailing separator character
// does not return true if path is a solitary drive letter (e.g. "C:").
// the same consideration applies regarding relative drive references as
// mentioned in appendPathSeparator.
bool hasTrailingPathSeparator (const char *str)
{
  return isPathSeparator(str[strlen (str) - 1]);
}

// strips trailing separator character from path
// will strip a trailing separator right after drive letter (e.g. "C:\").
// calling functions must be careful not to let this trip them up if they
// are passed any user-specified input.
void trimTrailingPathSeparator (char *str)
{
  char *s = str + strlen (str) - 1 ;
  if (isPathSeparator(*s))
    *s = '\0' ;
}

// strips leading and trailing double-quotes from a string.
// does not check that both are present, just removes them
// if they are there. returns new start of string.
char *trimDoubleQuotes (char *str)
{
  if (str[0] == '"')
    str++;
  char *s = str + strlen (str) - 1 ;
  if (*s == '"')
    *s = '\0' ;
  return str;
}

// strips trailing separator character from path
void validatePath (char *s)
{
  if (s [1] == ':' && strlen (s) < 4)
    return ; // make sure we don't trim a trailing separator right after a drive letter (e.g. "C:\")
  trimTrailingPathSeparator (s);
}

int joinPath (char *out, const char *path, const char *name)
{
  strcpy (out, path) ;
  appendPathSeparator (out);
  strcat (out, name) ;
  return ((int) strlen (out)) ;
}

// set at the start of WinMain by preparse_unattended, before anything can show a message or write a setting; the
// flags of preparse_commandline say the same from the time it has run
static bool             UnattendedCommandLine = false ;

// A start nobody is watching: /EXIT, /DEMO or /BENCHMARK on the command line. Such an instance writes none of the
// program's state (the run counter, the window places, the last render, the mark that a render is running, the
// editor's open files): it leaves the settings files as it found them, byte for byte. A choice made in its menus or
// dialogs is still saved when it is made, as in any instance. It shows no message box that would wait for an answer
// before something the user did in it, since a script that started it would wait for the click; it neither looks for
// another instance to hand its command line to, nor is it found by a later start (find_instance).
bool UnattendedStart (void)
{
  return (UnattendedCommandLine || exit_after_render || demo_mode || benchmark_mode) ;
}

// PutHKCU for a piece of the program's state, as opposed to a choice of the user's: nothing in an unattended start
template <typename T> static bool PutStateHKCU (const char *section, const char *entry, T value)
{
  return (UnattendedStart () || PutHKCU (section, entry, value)) ;
}

// The program itself writes nothing into the registry. What it once kept there (the install time) is in the settings
// folder's pvengine.ini, in the section [Registry], named "key\value" (Software\POV-Ray\InstallTime64). The registry is
// only read, and with /INIDIR only for the install time of a settings folder that has none (GetInstallTime).
static std::string registry_entry (const char *keyName, const char *valName)
{
  return (std::string (keyName) + "\\" + valName) ;
}

// Writes a value into the registry. Only /INSTALL does that (InstallSettings), at the user's own word, as an installer
// would; nothing else may, which is why no other file can call this.
static bool reg_printf (bool useHKCU, char *keyName, char *valName, char *format, ...)
{
  char                  str [2048] ;
  HKEY                  hKey ;
  va_list               arg_ptr ;

  if (strlen (format) > sizeof (str) - 256)
    return (false) ;
  if (RegCreateKeyEx (useHKCU ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE, keyName, 0, "", REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS)
  {
    va_start (arg_ptr, format) ;
    vsprintf (str, format, arg_ptr) ;
    va_end (arg_ptr) ;
    RegSetValueEx (hKey, valName, 0, REG_SZ, (BYTE *) str, (int) strlen (str) + 1) ;
    RegCloseKey (hKey) ;
    return (true) ;
  }
  return (false) ;
}

// An instance's settings folder, as a window property of its main window: none without /INIDIR, else a hash of the
// folder's full path in lower case. Instances find each other (Keep Single Instance) only when the two agree.
// An unattended start's main window has UnattendedTag, which no instance looks for (a tag is 0 or odd): a file the
// user opens while a script's render runs is not handed to an instance that is about to exit.
static const char       SettingsDirProperty [] = "POV-Ray.SettingsFolder" ;
static const DWORD      UnattendedTag = 2 ;

static DWORD settings_dir_tag (void)
{
  DWORD       hash = 2166136261u ;                  // FNV-1a

  if (!SettingsDirGiven)
    return (0) ;
  for (const char *s = SettingsPath ; *s != '\0' ; s++)
    hash = (hash ^ (unsigned char) tolower ((unsigned char) *s)) * 16777619u ;
  return (hash | 1) ;
}

static BOOL CALLBACK find_instance_proc (HWND hwnd, LPARAM lParam)
{
  char        name [128] ;

  if (GetClassName (hwnd, name, sizeof (name)) == 0 || strcmp (name, PovMainWinClass) != 0)
    return (TRUE) ;
  if ((DWORD) (ULONG_PTR) GetProp (hwnd, SettingsDirProperty) != settings_dir_tag ())
    return (TRUE) ;
  *(HWND *) lParam = hwnd ;
  return (FALSE) ;
}

// the main window of another instance that uses the same settings folder, or NULL
static HWND find_instance (void)
{
  HWND        hwnd = NULL ;

  EnumWindows (find_instance_proc, (LPARAM) &hwnd) ;
  return (hwnd) ;
}

// /INIDIR: the folder made absolute, created if absent (with its parents) and tried for writing; false after a message.
// Without mayCreate (an unattended start, which creates nothing) the folder is taken as it is found: it is neither made
// nor written to, and one that is not there simply holds no settings.
static bool set_settings_dir (const char *Dir, bool mayCreate)
{
  char        full [_MAX_PATH] ;
  char        str [_MAX_PATH * 2] ;
  char        *name ;

  DWORD n = GetFullPathName (Dir, sizeof (full), full, &name) ;
  // room for a separator and the longest name used in it ("pvedit-macros.ini", "themes\..."): 40 characters
  if (n == 0 || n >= sizeof (full) - 40)
  {
    sprintf (str, "The folder following '/INIDIR' is too long (at most %u characters):\n\n%.*s", (unsigned) (sizeof (full) - 41), _MAX_PATH, Dir) ;
    MessageBox (NULL, str, "Commandline processing error", MB_ICONSTOP) ;
    return (false) ;
  }
  trimTrailingPathSeparator (full) ;
  if (mayCreate)
  {
    if (!dirExists (full))
      SHCreateDirectoryEx (NULL, full, NULL) ;
    HANDLE h = INVALID_HANDLE_VALUE ;
    if (dirExists (full))
    {
      // a name of this process's own: instances started together must not trip over each other's file
      sprintf (str, "%s\\pvengine-write-test-%lu.tmp", full, (unsigned long) GetCurrentProcessId ()) ;
      h = CreateFile (str, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL) ;
    }
    if (h == INVALID_HANDLE_VALUE)
    {
      sprintf (str, "The settings folder given with '/INIDIR' cannot be created or written:\n\n%s\n\n"
                    "POV-Ray for Windows does not start, so that it never uses other settings than those asked for.", full) ;
      MessageBox (NULL, str, "Commandline processing error", MB_ICONSTOP) ;
      return (false) ;
    }
    CloseHandle (h) ;
  }
  strcpy (SettingsPath, full) ;
  appendPathSeparator (SettingsPath) ;
  SettingsDirGiven = true ;
  return (true) ;
}

// One text value of the registry, read only: "" if the key or the value is not there, or the value is not text.
static std::string registry_string (HKEY root, const char *keyName, const char *valName)
{
  char        str [_MAX_PATH * 2] ;
  HKEY        key ;
  DWORD       len = sizeof (str) - 1 ;
  DWORD       type = 0 ;

  if (RegOpenKeyEx (root, keyName, 0, KEY_READ, &key) != ERROR_SUCCESS)
    return (std::string ()) ;
  LONG result = RegQueryValueEx (key, valName, 0, &type, (BYTE *) str, &len) ;
  RegCloseKey (key) ;
  if (result != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
    return (std::string ()) ;
  str [len] = '\0' ;                                // a value may have been stored without its final zero
  return (std::string (str)) ;
}

// a value under one version's key ("v3.7"), the user's own entry before the machine's
static std::string registry_version_string (const char *version, const char *valName)
{
  std::string keyName = std::string ("Software\\" REGKEY "\\") + version + "\\Windows" ;
  std::string value = registry_string (HKEY_CURRENT_USER, keyName.c_str (), valName) ;

  if (value.empty ())
    value = registry_string (HKEY_LOCAL_MACHINE, keyName.c_str (), valName) ;
  return (value) ;
}

static bool place_dir_exists (const std::string& name)
{
  DWORD attributes = GetFileAttributes (name.c_str ()) ;

  return (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) ;
}

static bool place_file_exists (const std::string& name)
{
  DWORD attributes = GetFileAttributes (name.c_str ()) ;

  return (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) ;
}

// What this machine says about where things are, for ChoosePlaces (pvplaces.h) to decide from. The registry is only
// read, and with /INIDIR not at all. Called when /INIDIR and the unattended flag are known.
static void gather_place_facts (PlaceFacts& facts)
{
  // The versions whose settings can be taken over, nearest first. The betas of this generation kept theirs in
  // Documents\POV-Ray\v<generation>-beta\ini, and those files are this program's own; then the two generations before.
  static const char * const olderNames [] = { "v" POV_RAY_GENERATION "-beta", "v3.7", "v3.6" } ;
  char        str [_MAX_PATH] ;
  char        *s ;
  DWORD       n ;

  str [0] = '\0' ;
  n = GetModuleFileName (NULL, str, sizeof (str)) ;
  if (n != 0 && n < sizeof (str) && (s = findLastPathSeparator (str)) != NULL)
  {
    *s = '\0' ;
    facts.programDir = str ;
  }
  if (SettingsDirGiven)
    facts.givenSettingsDir = SettingsPath ;
  if (SHGetFolderPath (NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, str) == S_OK)
    facts.userDir = str ;
  else if ((n = GetEnvironmentVariable ("USERPROFILE", str, sizeof (str))) != 0 && n < sizeof (str))
    facts.userDir = str ;
  if (SHGetFolderPath (NULL, CSIDL_MYDOCUMENTS, NULL, SHGFP_TYPE_CURRENT, str) == S_OK)
    facts.shellDocumentsDir = str ;
  if (!SettingsDirGiven)
  {
    facts.registryHome = registry_version_string (REGVERKEY, "Home") ;
    facts.registryDocPath = registry_version_string (REGVERKEY, "DocPath") ;
    for (size_t i = 0 ; i < sizeof (olderNames) / sizeof (olderNames [0]) ; i++)
    {
      OlderVersion older ;
      older.name = olderNames [i] ;
      older.home = registry_version_string (olderNames [i], "Home") ;
      older.docPath = registry_version_string (olderNames [i], "DocPath") ;
      older.sameGeneration = i == 0 ;
      facts.older.push_back (older) ;
    }
  }
  facts.unattended = UnattendedCommandLine ;
  facts.dirExists = place_dir_exists ;
  facts.fileExists = place_file_exists ;
}

// the registry's install time, of this build and of the other one (64 or 32 bit): "" where there is none
static void registry_install_times (std::string& own, std::string& other)
{
#ifdef _WIN64
  const char *otherName = "InstallTime32" ;
#else
  const char *otherName = "InstallTime64" ;
#endif

  own = registry_string (HKEY_CURRENT_USER, "Software\\" REGKEY, INSTALLTIMEKEY) ;
  other = registry_string (HKEY_CURRENT_USER, "Software\\" REGKEY, otherName) ;
}

// The install time, which marks this user's update requests and crash reports: the settings folder's own, kept in its
// pvengine.ini. A folder that has none takes the registry's, so that one user keeps one mark, or else the present time
// (ChooseInstallTime in pvplaces.h), and keeps it from then on; an unattended start stores nothing. Before the settings
// folder is known (the first lines of WinMain) the answer is the registry's or the present time. Never NULL.
char *GetInstallTime (void)
{
  static char str [64] ;
  char        now [32] ;
  bool        known = EngineIniFileName [0] != '\0' ;
  FILETIME    file_time ;
  SYSTEMTIME  system_time ;
  std::string own ;
  std::string other ;
  std::string entry = registry_entry ("Software\\" REGKEY, INSTALLTIMEKEY) ;

  str [0] = '\0' ;
  if (known)
    GetPrivateProfileString ("Registry", entry.c_str (), "", str, sizeof (str), EngineIniFileName) ;
  if (str [0] != '\0')
    return (str) ;

  registry_install_times (own, other) ;
  GetSystemTime (&system_time) ;
  bool haveNow = SystemTimeToFileTime (&system_time, &file_time) != 0 ;
  if (haveNow)
    sprintf (now, "%I64u", ((unsigned __int64) file_time.dwHighDateTime << 32) | file_time.dwLowDateTime) ;
  else
    strcpy (now, "Unknown") ;
  InstallTime chosen = ChooseInstallTime ("", own, other, now) ;
  strncpy (str, chosen.value.c_str (), sizeof (str) - 1) ;
  str [sizeof (str) - 1] = '\0' ;
  // kept in a pvengine.ini that is there: this never makes the file, whose first contents are set_up_places' to write
  if (known && chosen.store && (haveNow || chosen.value != now) && !UnattendedStart () && fileExists (EngineIniFileName))
    PutHKCU ("Registry", entry.c_str (), str) ;
  return (str) ;
}

// a folder's name without its final separator
static std::string without_separator (const std::string& folder)
{
  if (!folder.empty () && isPathSeparator (folder [folder.size () - 1]))
    return (folder.substr (0, folder.size () - 1)) ;
  return (folder) ;
}

// and with one: "" stays ""
static std::string with_separator (const std::string& folder)
{
  return (folder.empty () || isPathSeparator (folder [folder.size () - 1]) ? folder : folder + "\\") ;
}

// Copies the files and sub-folders of one settings folder into another (both names end in a separator). The source is
// only read. A file that is there already is left as it is, and a link to a folder elsewhere is not followed. Returns
// the number of files and folders that could not be copied.
static unsigned copy_settings_folder (const std::string& from, const std::string& to, int depth)
{
  WIN32_FIND_DATA       data ;
  unsigned              failed = 0 ;

  HANDLE find = FindFirstFile ((from + "*").c_str (), &data) ;
  if (find == INVALID_HANDLE_VALUE)
    return (1) ;
  do
  {
    std::string name = data.cFileName ;
    if (name == "." || name == "..")
      continue ;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
      if ((data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        continue ;
      if (depth >= 8 || (!CreateDirectory ((to + name).c_str (), NULL) && GetLastError () != ERROR_ALREADY_EXISTS))
        failed++ ;
      else
        failed += copy_settings_folder (from + name + "\\", to + name + "\\", depth + 1) ;
    }
    else if (!CopyFile ((from + name).c_str (), (to + name).c_str (), TRUE) && GetLastError () != ERROR_FILE_EXISTS)
      failed++ ;
  } while (FindNextFile (find, &data)) ;
  FindClose (find) ;
  return (failed) ;
}

// Rewrites a settings file that was copied here, because of what it says about the folder it was copied from. Repoint: the
// function that does it with the file's text (pvplaces.h), and counts. Returns the number of places changed; a file that is
// not there, or cannot be read or written, is left as it is.
static size_t repoint_settings_file (const std::string& file, const std::function<std::string (const std::string&, size_t *)>& repoint)
{
  std::string text ;
  char        buffer [4096] ;
  size_t      n ;
  size_t      changed = 0 ;

  FILE *f = fopen (file.c_str (), "rb") ;
  if (f == NULL)
    return (0) ;
  while (text.size () < 16 * 1024 * 1024 && (n = fread (buffer, 1, sizeof (buffer), f)) > 0)
    text.append (buffer, n) ;
  bool whole = feof (f) != 0 ;
  fclose (f) ;
  if (!whole)
    return (0) ;
  std::string moved = repoint (text, &changed) ;
  if (changed == 0 || (f = fopen (file.c_str (), "wb")) == NULL)
    return (0) ;
  bool written = fwrite (moved.data (), 1, moved.size (), f) == moved.size () ;
  if (fclose (f) != 0)
    written = false ;
  return (written ? changed : 0) ;
}

// The question about an earlier version's settings (ChoosePlaces says when it is due, and what was found): asked once,
// since after either answer the settings folder exists. Returns the index of the source to take over, or -1 for new
// settings.
static int ask_take_over (const Places& places)
{
  std::vector<AskChoice>  choices ;
  AskChoice               choice ;
  std::string             folder = without_separator (places.settings) ;
  std::string             text ;

  for (size_t i = 0 ; i < places.sources.size () ; i++)
  {
    choice.Text = "Take over the settings of POV-Ray " + VersionLabel (places.sources [i].name) ;
    choice.Note = without_separator (places.sources [i].dir) ;
    choices.push_back (choice) ;
  }
  choice.Text = "Start with new settings" ;
  choice.Note = "Nothing is taken over." ;
  choices.push_back (choice) ;

  text = "This version of POV-Ray for Windows keeps its settings in a folder of its own, which does not exist yet:\n\n" + folder +
         "\n\nSettings of an earlier version were found. They can be taken over into the new folder now. "
         "The earlier version's own files stay as they are." ;
  int chosen = AskChoices (NULL, hInstance, IDI_PVENGINE, "POV-Ray for Windows", "Take over your earlier settings?", text.c_str (), choices, 0) ;
  if (chosen < 0)
  {
    // no task dialog on this system: a plain question about the nearest of them
    text = "This version of POV-Ray for Windows keeps its settings in a folder of its own, which does not exist yet:\n\n" + folder +
           "\n\nSettings of POV-Ray " + VersionLabel (places.sources [0].name) + " were found in\n\n" + without_separator (places.sources [0].dir) +
           "\n\nTake them over into the new folder? They stay where they are as well. 'No' starts with new settings." ;
    chosen = MessageBox (NULL, text.c_str (), "POV-Ray for Windows", MB_YESNO | MB_ICONQUESTION) == IDYES ? 0 : -1 ;
  }
  return (chosen >= 0 && (size_t) chosen < places.sources.size () ? chosen : -1) ;
}

// a text that is part of the program, as a resource; empty if it is not there
static std::string text_resource (int Id)
{
  HRSRC                     resource = FindResource (hInstance, MAKEINTRESOURCE (Id), RT_RCDATA) ;
  HGLOBAL                   handle = resource != NULL ? LoadResource (hInstance, resource) : NULL ;
  const void                *data = handle != NULL ? LockResource (handle) : NULL ;

  return (data != NULL ? std::string ((const char *) data, SizeofResource (hInstance, resource)) : std::string ()) ;
}

// One of the files that a settings folder starts with, beside the pvengine.ini that the program writes itself; one that is
// there stays. Their texts are part of the program: so a new folder is complete without an installation, and what somebody
// has changed in an older folder does not come back where new settings were asked for.
static void write_starter_file (int Id, const char *Name)
{
  std::string               file = std::string (SettingsPath) + Name ;
  std::string               text = text_resource (Id) ;
  FILE                      *f ;

  if (text.empty () || place_file_exists (file) || (f = fopen (file.c_str (), "wb")) == NULL)
    return ;
  text = WithWindowsLineEnds (text.data (), text.size ()) ;
  bool written = fwrite (text.data (), 1, text.size (), f) == text.size () ;
  if (fclose (f) != 0 || !written)
    DeleteFile (file.c_str ()) ;                    // (a list of sizes that breaks off is worse than none)
}

// what the message pane says about the folders in use, once it exists (WinMain prints it at the end of the start-up)
static std::vector<std::string> PlaceNotes ;

// Where the program's own files, the documents and the settings are (pvplaces.h has the rules), the question about an
// earlier version's settings, and a new settings folder's first file. Called once, early in WinMain: /INIDIR and the
// unattended flag are known, and nothing has read a setting yet. A missing registry entry never stops the program.
// False, after a message, only if a folder's name is too long to be used.
static bool set_up_places (void)
{
  static const char * const homeHow [] = { "found above the program", "from the registry", "the program's own folder" } ;
  static const char * const settingsHow [] = { "given with /INIDIR", "in your user folder", "in the documents folder" } ;
  static std::string  takenOver ;
  PlaceFacts          facts ;

  gather_place_facts (facts) ;
#ifdef POVRAY_IS_BETA
  Places places = ChoosePlaces (facts, POVWIN_DIR_VERSION_STRING, POV_RAY_GENERATION, true) ;
#else
  Places places = ChoosePlaces (facts, POVWIN_DIR_VERSION_STRING, POV_RAY_GENERATION, false) ;
#endif

  // room for a separator and the longest name used in a folder, as set_settings_dir has it
  if (places.home.size () >= _MAX_PATH - 40 || places.documents.size () >= _MAX_PATH - 40 || places.settings.size () >= _MAX_PATH - 40)
  {
    if (!UnattendedStart ())
      MessageBox (NULL, "The name of the program's folder, of the documents folder or of the settings folder is too long.\n\n"
                        "POV-Ray for Windows does not start.", "Critical Error", MB_ICONSTOP) ;
    return (false) ;
  }
  strcpy (BinariesPath, places.home.c_str ()) ;
  strcpy (DocumentsPath, places.documents.c_str ()) ;
  strcpy (SettingsPath, places.settings.c_str ()) ;
  sprintf (ToolIniFileName, "%spvtools.ini", SettingsPath) ;
  sprintf (EngineIniFileName, "%spvengine.ini", SettingsPath) ;
  homeInferred = !SettingsDirGiven && facts.registryHome.empty () ;
  UserSettingsRoot [0] = '\0' ;
  if (places.settingsFrom == kSettingsUser)
  {
    // <user folder>\.povray\, the folder above the settings folder
    std::string root = without_separator (places.settings) ;
    size_t cut = root.find_last_of ('\\') ;
    if (cut != std::string::npos)
      strcpy (UserSettingsRoot, root.substr (0, cut + 1).c_str ()) ;
  }

  // the question comes before the folder is made: once the folder is there, it is not due again
  int chosen = places.askTakeOver ? ask_take_over (places) : -1 ;

  // an unattended start creates nothing (mayCreate is false then)
  if (places.mayCreate)
  {
    if (places.documentsFrom == kDocsDefault && !place_dir_exists (without_separator (places.documents)))
      SHCreateDirectoryEx (NULL, without_separator (places.documents).c_str (), NULL) ;
    if (places.settingsFrom != kSettingsGiven && !place_dir_exists (without_separator (places.settings)))
      SHCreateDirectoryEx (NULL, without_separator (places.settings).c_str (), NULL) ;
  }

  PlaceNotes.push_back (std::string ("Installation folder: ") + without_separator (places.home) + " (" + homeHow [places.homeFrom] + ")") ;
  PlaceNotes.push_back (std::string ("Settings folder: ") + without_separator (places.settings) + " (" + settingsHow [places.settingsFrom] + ")") ;

  if (!place_dir_exists (without_separator (places.settings)))
  {
    if (places.mayCreate)
      PlaceNotes.push_back ("The settings folder could not be created: settings are not saved.") ;
  }
  else if (places.mayCreate && !place_file_exists (EngineIniFileName))
  {
    if (chosen >= 0)
    {
      const SettingsSource& source = places.sources [chosen] ;
      const bool underIni = source.dir.size () > 4 && _stricmp (source.dir.c_str () + source.dir.size () - 4, "ini\\") == 0 ;
      std::string note = "Settings taken over from " + without_separator (source.dir) + " (POV-Ray " + VersionLabel (source.name) + ")." ;

      if (source.sameGeneration)
      {
        // this program's own files: the folder is copied whole, and what its files say about the old folder is re-pointed
        unsigned failed = copy_settings_folder (source.dir, places.settings, 0) ;
        auto repoint = [&] (const std::string& text, size_t *changed) { return (RepointSettingsText (text, source.dir, places.settings, changed)) ; } ;
        repoint_settings_file (places.settings + "pvengine.ini", repoint) ;
        repoint_settings_file (places.settings + "pvedit.ini", repoint) ;
        if (underIni)
          repoint_settings_file (places.settings + "pvtools.ini", RepointToolsText) ;
        if (failed != 0)
        {
          char count [64] ;
          sprintf (count, " %u of its files could not be copied.", failed) ;
          note += count ;
        }
      }
      else if (underIni)
      {
        // an earlier generation: what cloneOldIni brings from <folder>ini\pvengine.ini
        cloneOldIni (source.dir.substr (0, source.dir.size () - 4), EngineIniFileName) ;
      }
      PlaceNotes.push_back (note) ;

      // the editor may bring its own settings from that version's registry key, if it is a version that has one
      for (size_t i = 0 ; i < facts.older.size () ; i++)
      {
        if (facts.older [i].name == source.name)
        {
          takenOver = source.name ;
          TakenOverVersions [0] = takenOver.c_str () ;
          TakenOverFolders.push_back (with_separator (facts.older [i].docPath)) ;
          TakenOverFolders.push_back (with_separator (facts.older [i].home)) ;
        }
      }
    }
    if (!place_file_exists (EngineIniFileName))
      cloneOldIni ("", EngineIniFileName) ;         // new settings: the default file
    write_starter_file (ID_STARTER_POVRAY, "povray.ini") ;
    write_starter_file (ID_STARTER_QUICKRES, "quickres.ini") ;
    write_starter_file (ID_STARTER_KEYWORDS, "user-keywords.txt") ;
  }
  // the list of tools at any time, not only in a new folder: without it the Tools menu is empty, and nothing in the program
  // tells how to fill it
  if (places.mayCreate)
    write_starter_file (ID_STARTER_TOOLS, "pvtools.ini") ;

  // once more (WinMain's first lines did it), now that the settings folder and with it the install time are known
  GenerateDumpMeta (false) ;
  return (true) ;
}

// the list of changes is part of the program, as a resource. this makes it available under the same kind of name as the
// other files that are built in.
static void registerChangesFile (void)
{
  static std::string        text ;      // it has to stay in memory, and a resource has no zero at its end

  text = text_resource (ID_CHANGES) ;
  if (!text.empty ())
    RegisterBuiltinText ("changes.txt", text.c_str ()) ;
}

int parse_commandline (char *s)
{
  char        *prevWord = NULL ;
  char        inQuote = '\0' ;
  static char str [_MAX_PATH * 3] ;
  static char filename [_MAX_PATH] ;

  argc = 0 ;
  GetModuleFileName (hInstance, filename, sizeof (filename) - 1) ;
  argv [argc++] = filename ;
  s = strncpy (str, s, sizeof (str) - 1) ;
  while (*s)
  {
    switch (*s)
    {
      case '"' :
      case '\'' :
           if (inQuote)
           {
             if (*s == inQuote)
               inQuote = 0 ;
           }
           else
           {
             inQuote = *s ;
             if (prevWord == NULL)
               prevWord = s ;
           }
           break ;

      case ' ' :
      case '\t' :
           if (!inQuote)
           {
             if (prevWord != NULL)
             {
               *s = '\0' ;
               argv [argc++] = prevWord ;
               prevWord = NULL ;
             }
           }
           break ;

      default :
           if (prevWord == NULL)
             prevWord = s ;
           break ;
    }
    if (argc >= MAX_ARGV - 1)
      break ;
    s++ ;
  }
  if (prevWord != NULL && argc < MAX_ARGV - 1)
    argv [argc++] = prevWord ;
  argv [argc] = NULL ;
  return (argc) ;
}

int InstallSettings (char *binpath, char *docpath, bool quiet)
{
  char        base [_MAX_PATH] ;
  char        str [_MAX_PATH] ;
  char        *s ;

  // we attempt to infer the install dir if it's not supplied
  if (binpath == NULL)
  {
    if (_getcwd (base, sizeof (base) - 1) == NULL)
    {
      if (!quiet)
        MessageBox (NULL, "Could not get current directory - cannot infer home path. Please supply it on the command-line",
                          "POV-Ray for Windows - running INSTALL option", MB_OK | MB_ICONSTOP) ;
      return 5 ;
    }
    if (strlen (base) < 3 || (strlen (base) == 3 && base [1] == ':' && isPathSeparator(base [2])))
    {
      if (!quiet)
      {
        sprintf (str, "Current dir '%s' is root - cannot infer home path. Please supply it on the command-line.", base) ;
        MessageBox (NULL, str, "POV-Ray for Windows - running INSTALL option", MB_OK | MB_ICONSTOP) ;
      }
      return 10 ;
    }
    // the strlen test covers the case where base is "\\" (i.e. a network path) or a bare drive (e.g. "c:").
    if (!StripPathComponent (base, 1) || strlen(base) < 3)
    {
      if (!quiet)
        MessageBox (NULL, "Cannot infer home path. Please supply it on the command-line.",
                          "POV-Ray for Windows - running INSTALL option", MB_OK | MB_ICONSTOP) ;
      return 15 ;
    }
  }
  else
  {
    strcpy (str, binpath) ;
    s = trimDoubleQuotes(str);
    validatePath (s) ;
    if (GetFullPathName (s, sizeof (base), base, NULL) == 0)
    {
      sprintf (str, "GetFullPathName() for '%s' failed [0x%08x]", s, GetLastError ()) ;
      MessageBox (NULL, str, "POV-Ray for Windows - running INSTALL option", MB_OK | MB_ICONSTOP) ;
    }
  }
  if (!dirExists (base))
  {
    if (!quiet)
    {
      sprintf (str, "Could not stat directory '%s'", base) ;
      MessageBox (NULL, str, "POV-Ray for Windows - running INSTALL option", MB_OK | MB_ICONSTOP) ;
    }
    return 20 ;
  }

  if (docpath != NULL)
  {
    if (!dirExists(docpath))
    {
      // if the path doesn't exist and quiet is selected, we continue, assuming that
      // by the time povray is ready to be used, it will either exist or be able to be
      // created. note that we do auto-create the path if possible (i.e. the parent
      // directory exists and is writable by the user who launches POV-Ray).
      if (!quiet)
        if (MessageBox (NULL, "Could not verify supplied user files path: use it anyway?\n(Selecting NO will exit.)", "POV-Ray for Windows - running INSTALL option", MB_YESNO | MB_ICONEXCLAMATION) == IDNO)
          return 30;
    }
    reg_printf (true, "Software\\" REGKEY "\\" REGVERKEY "\\Windows", "DocPath", "%s\\", docpath);
  }

  if (!reg_printf (true, "Software\\" REGKEY "\\" REGVERKEY "\\Windows", "Home", "%s\\", base))
  {
    if (!quiet)
      MessageBox (NULL, "Failed to write to HKCU in registry", "POV-Ray for Windows - running INSTALL option", MB_OK | MB_ICONSTOP) ;
    return 35 ;
  }

  // it's ok for this to fail as they may not have administrative rights
  reg_printf (false, "Software\\" REGKEY "\\" REGVERKEY "\\Windows", "Home", "%s\\", base) ;

  if (!quiet)
  {
    sprintf (str, "[Home path is %s]\n\nSuccess!", base) ;
    MessageBox (NULL, str, "POV-Ray for Windows - running INSTALL option", MB_OK | MB_ICONINFORMATION) ;
  }
  return (0) ;
}

char *GetExceptionDescription (DWORD code)
{
  switch (code)
  {
    case EXCEPTION_ACCESS_VIOLATION :
         return ("a memory access violation") ;

    case EXCEPTION_DATATYPE_MISALIGNMENT :
         return ("a datatype misalignment") ;

    case EXCEPTION_FLT_DENORMAL_OPERAND :
         return ("a denormal floating point operand") ;

    case EXCEPTION_FLT_DIVIDE_BY_ZERO :
         return ("a floating point divide by zero") ;

    case EXCEPTION_FLT_INEXACT_RESULT :
         return ("an inexact floating-point result") ;

    case EXCEPTION_FLT_INVALID_OPERATION :
         return ("an invalid floating-point operation") ;

    case EXCEPTION_FLT_OVERFLOW :
         return ("a floating-point overflow") ;

    case EXCEPTION_FLT_STACK_CHECK :
         return ("a floating-point stack over/underflow") ;

    case EXCEPTION_FLT_UNDERFLOW :
         return ("a floating-point underflow") ;

    case EXCEPTION_INT_DIVIDE_BY_ZERO :
         return ("an integer divide by zero") ;

    case EXCEPTION_INT_OVERFLOW :
         return ("an integer overflow") ;

    case EXCEPTION_PRIV_INSTRUCTION :
         return ("the execution of a privileged instruction") ;

    case EXCEPTION_IN_PAGE_ERROR :
         return ("a page error") ;

    case EXCEPTION_ILLEGAL_INSTRUCTION :
         return ("the execution of an illegal instruction") ;

    case EXCEPTION_NONCONTINUABLE_EXCEPTION :
         return ("a continuation after a noncontinuable exception") ;

    case EXCEPTION_STACK_OVERFLOW :
         return ("a stack overflow") ;

    case EXCEPTION_INVALID_DISPOSITION :
         return ("an invalid disposition") ;

    case EXCEPTION_GUARD_PAGE :
         return ("a guard page exception") ;

    case EXCEPTION_INVALID_HANDLE :
         return ("an invalid handle exception") ;

    default :
         return NULL ;
  }
}

#if POV_RAY_HAS_CRASHDUMP_UPLOAD || POV_RAY_HAS_UPDATE_CHECK
// this pulls in the code for update checks and crash dump submission.
// it is only used in official releases made by the POV-Ray developers,
// so the source is not included in the public distribution.
#include "official.h"
#else
LONG WINAPI ExceptionHandler(struct _EXCEPTION_POINTERS* ExceptionInfo)
{
  char                        *s;
  long                        timestamp = _time32(NULL);
  PCONTEXT                    c ;
  static char                 str[2048] ;
  static boost::mutex         mtx;
  boost::mutex::scoped_lock   l(mtx);

  c = ExceptionInfo->ContextRecord ;
  const char *desc = GetExceptionDescription(ExceptionInfo->ExceptionRecord->ExceptionCode);
  if (desc == NULL)
    desc = "an unrecognized exception" ;
  sprintf (str,
           "Unfortunately, it appears that %s at address 0x%p has caused this unofficial POV-Ray build to crash. "
           "This dialog will allow you to choose whether or not a dump file (useful for diagnostics) is written.\n\n"
           "NOTE: If you were running a render, you should be able to recover the part that had already been generated. "
           "See the 'Continue' (+c) option in the documentation for more information about this.\n\n"
           "Would you like to write a dump file?",
           desc,
#ifdef _WIN64
           c->Rip);
#else
           c->Eip);
#endif
  DWORD result = MessageBox (NULL, str, "POV-Ray for Windows", MB_ICONSTOP | MB_TOPMOST | MB_TASKMODAL | MB_YESNO | MB_DEFBUTTON1 | MB_SETFOREGROUND) ;
  if (result == IDYES)
  {
    // write a full dump first, then a minidump. it's no big deal if the full dump write fails.
    WriteDump(ExceptionInfo, true, timestamp);
    if ((s = WriteDump(ExceptionInfo, false, timestamp)) != NULL)
    {
      MessageBox (main_window, "The dump was successfully saved.", "POV-Ray for Windows", MB_OK) ;
      povwin::ShowFileInFolder (NULL, s, 10000) ;       // the program ends right after this: give it the time it needs
      ExitProcess (1) ;
    }
  }
  else
    MessageBox (main_window, "POV-Ray will now exit.", "POV-Ray for Windows", MB_OK) ;
  ExitProcess (1) ;
  return (EXCEPTION_CONTINUE_SEARCH) ; // make compiler happy
}
#endif // POV_RAY_HAS_CRASHDUMP_UPLOAD

int execute_tool (char *s)
{
  int                   error ;
  STARTUPINFO           startupInfo ;
  PROCESS_INFORMATION   procInfo ;

  if (strlen (s) == 0)
  {
    PovMessageBox ("No command to run!", "Tool Error") ;
    return (0) ;
  }

  if (*s == '$')
  {
    switch (toupper (s[1]))
    {
      case 'S' :
           s += 2 ;
           while (*s == ' ')
             s++ ;
           if (strlen (s) == 0)
           {
             PovMessageBox ("No file to open!", "Tool Error") ;
             return (0) ;
           }
           // no action is named, so that it is the default one, as for a double click: only then does a folder open in
           // the user's own file manager
           if ((error = PtrToInt (ShellExecute (main_window, NULL, s, NULL, NULL, SW_SHOWNORMAL))) <= 32)
             PovMessageBox ("ShellExecute failed", "Tool Error") ;
           return (error) ;

      case 'E' :
           s += 2 ;
           while (*s == ' ')
             s++ ;
           if (strlen (s) == 0)
           {
             PovMessageBox ("No file to open!", "Tool Error") ;
             return (0) ;
           }
           return EditOpenFile(s) ? 0 : 1;
    }
  }

  startupInfo.cb               = sizeof (STARTUPINFO) ;
  startupInfo.lpReserved       = 0 ;
  startupInfo.lpDesktop        = NULL ;
  startupInfo.lpTitle          = NULL ;
  startupInfo.dwX              = 0 ;
  startupInfo.dwY              = 0 ;
  startupInfo.dwXSize          = 0 ;
  startupInfo.dwYSize          = 0 ;
  startupInfo.dwXCountChars    = 0 ;
  startupInfo.dwYCountChars    = 0 ;
  startupInfo.dwFillAttribute  = 0 ;
  startupInfo.dwFlags          = STARTF_USESHOWWINDOW ;
  startupInfo.wShowWindow      = SW_SHOW ;
  startupInfo.cbReserved2      = 0 ;
  startupInfo.lpReserved2      = 0 ;

  if (CreateProcess (NULL, s, NULL, NULL, false, 0, NULL, NULL, &startupInfo, &procInfo) == false)
  {
    error = GetLastError () ;
    PovMessageBox ("Could not run program", "Tool Error") ;
    return (error) ;
  }

  // clean up
  CloseHandle (procInfo.hProcess) ;
  CloseHandle (procInfo.hThread) ;

  return (0) ;
}

void RenderInsertMenu (void)
{
  int         val ;
  char        str [_MAX_PATH] ;
  char        *s1 ;
  char        *s2 ;
  FILE        *f ;

  stop_rendering = false ;
  sprintf (str, "%sInsert Menu\\Images.ini", DocumentsPath) ;
  if ((f = fopen (str, "rt")) == NULL)
  {
    MessageBox (main_window, "Cannot open 'Images.ini' in Insert Menu directory", "Insert Menu Images", MB_OK | MB_ICONEXCLAMATION) ;
    return ;
  }
  InsertMenuSection = 0 ;
  InsertMenuSections.clear();
  while (fgets (str, sizeof (str), f) != NULL)
  {
    s1 = clean (str) ;
    if (*s1 == '[')
    {
      if ((s2 = strchr (s1, ']')) != NULL)
      {
        *s2  = '\0' ;
        val = std::atoi (++s1) ;
        if (val == 0)
          continue ;
        InsertMenuSections.push_back(val);
        if (InsertMenuSections.size() == MAX_INSERT_MENU_SECTIONS)
          break ;
      }
    }
  }
  fclose (f) ;
  if (InsertMenuSections.empty())
  {
    MessageBox (main_window, "No insert menu sections found in 'Images.ini'", "Insert Menu Images", MB_OK | MB_ICONSTOP) ;
    return ;
  }
  sprintf (str, "There are %u insert menu images to render. Press OK to start rendering these now.\n\n"
                "Once the render has started you can press the 'Stop Rendering' button to cancel the render job.", (unsigned int) InsertMenuSections.size()) ;
  if (MessageBox (main_window, str, "Insert Menu Images", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
    return ;
  PVEnableMenuItem (CM_RENDERSHOW, MF_GRAYED) ;
  update_menu_for_render (true) ;
  rendering_insert_menu = was_insert_render = no_status_output = true ;
  EditShowMessages (true) ;
  CalculateClientWindows (true) ;
  ShowWindow (message_window, SW_SHOW) ;
  sprintf (str, "%sInsert Menu", DocumentsPath) ;
  SetCurrentDirectory (str) ;
  StartInsertRender = true ;
}

int GetUCS2String(POVMSObjectPtr object, POVMSType key, char *result, int *maxlen)
{
  UCS2 *str = new UCS2 [*maxlen] ;
  int err = POVMSUtil_GetUCS2String (object, key, str, maxlen) ;
  if (err == kNoErr)
  {
    string abc = UCS2toASCIIString (str) ;
    strcpy (result, abc.c_str ()) ;
  }
  delete str ;
  return err ;
}

void ShowIsPaused(void)
{
  if (GetSession().BackendFailed() == false && rendersleep == false)
  {
    SleepTimeStart = clock () ;
    status_printf (StatusPPS, PPS_String (GetSession().GetPixelsRendered(), ClockTimeTotal / CLOCKS_PER_SEC)) ;
    say_status_message (StatusPPS, "PAUSED") ;
    rendersleep = true ;
    SendMessage (toolbar_window, TB_CHECKBUTTON, (WPARAM) CM_RENDERSLEEP, MAKELONG (1, 0)) ;
  }
}

char *getCommandLine (void)
{
  HKEY        key ;
  static char str [2048] ;
  DWORD       len = sizeof (str) ;

  str [0] = '\0' ;
  if (RegOpenKeyEx (HKEY_CURRENT_USER, "Software\\" REGKEY "\\" REGVERKEY "\\Windows", 0, KEY_READ, &key) == ERROR_SUCCESS)
  {
    RegQueryValueEx (key, "Command Line", 0, NULL, (BYTE *) str, &len) ;
    RegCloseKey (key) ;
  }
  return (str) ;
}

void setRunOnce (void)
{
#ifndef NOSETRUNONCE
  char        str [_MAX_PATH] ;
  HKEY        key ;
  DWORD       result ;

  // an instance with its own settings folder (/INIDIR) is not started again at the next logon: the entry would start
  // the program without the folder
  if (SettingsDirGiven)
    return ;
  if (RegCreateKeyEx (HKEY_CURRENT_USER,
                      "Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce",
                      0,
                      "",
                      REG_OPTION_NON_VOLATILE,
                      KEY_WRITE,
                      NULL,
                      &key,
                      &result) == ERROR_SUCCESS)
  {
    GetModuleFileName (hInstance, str, sizeof (str)) ;
    RegSetValueEx (key, "POV-Ray for Windows", 0, REG_SZ, (BYTE *) str, (int) strlen (str) + 1) ;
    RegCloseKey (key) ;
  }
#endif
}

void display_cleanup (bool unconditional)
{
  if (unconditional)
  {
    gDisplay.reset();
    return;
  }
  Display *d = gDisplay.get();
  if (d == NULL)
    return;
  WinDisplay *wd = dynamic_cast<WinDisplay *>(d);
  if (wd == NULL)
    return;
  if (wd->GetWidth() != render_width || wd->GetHeight() != render_height || !wd->IsRender())
  {
    gDisplay.reset();
    return;
  }
  wd->Clear();
}

void cancel_render (void)
{
  stop_rendering = true ;
  TheFileQueue.Stop () ;
  FileQueueChanged () ;
  // a real-time render's picture stops changing here, not when the render threads have stopped
  WinLegacyDisplay::FramesEnd (false) ;
  if (GetSession().BackendFailed())
  {
    render_stopped() ;
    return;
  }
  if (GetSession().CancelRender() == vfeNotRunning)
  {
    // we possibly have an anamolous situation
    MessageBox (main_window, "Warning: had to force state to stopped", "Cancel Render", MB_OK | MB_ICONEXCLAMATION) ;
    render_stopped() ;
  }
}

#ifdef RTR_SUPPORT
// A scene that wants the camera and may not use it fails. The program then asks the user, and after a yes it renders the
// scene again just as it was started, for which every start leaves a note.
static struct
{
  bool                  IgnoreSource ;
  bool                  OwnCommandLine ;        // not the one in the toolbar
  bool                  OwnRegion ;             // a region selected for that render only
  char                  CommandLine [sizeof (command_line)] ;
  char                  SourceFile [sizeof (source_file_name)] ;
  char                  Region [sizeof (RegionStr)] ;
} LastStart ;
static bool             CameraGranted ;         // the render that starts next may use the camera

static void note_start (bool ignore_source_file)
{
  LastStart.IgnoreSource = ignore_source_file ;
  LastStart.OwnCommandLine = restore_command_line ;
  LastStart.OwnRegion = temp_render_region ;
  strcpy (LastStart.CommandLine, command_line) ;
  strcpy (LastStart.SourceFile, source_file_name) ;
  strcpy (LastStart.Region, RegionStr) ;
  TheCameraPermission.RenderStarts (CameraGranted) ;
  CameraGranted = false ;
}

static void start_again (void)
{
  if (LastStart.OwnCommandLine)
  {
    if (!restore_command_line)
      strcpy (old_command_line, command_line) ;
    restore_command_line = true ;
    strcpy (command_line, LastStart.CommandLine) ;
  }
  strcpy (source_file_name, LastStart.SourceFile) ;
  strcpy (RegionStr, LastStart.Region) ;
  temp_render_region = LastStart.OwnRegion ;
  start_rendering (LastStart.IgnoreSource) ;
  temp_render_region = false ;
}

static void ask_for_camera (void)
{
  // while files wait in the queue the question has an end: the user may have left the computer to them
  CameraAnswer          answer = AskForCamera (main_window, InputFileName.c_str (), TheFileQueue.Ready (auto_render != 0) ? 60 : 0) ;

  if (answer == caAlways && !GetVideoCaptureAllowed ())
    SendMessage (main_window, WM_COMMAND, CM_ALLOWVIDEOCAPTURE, 0) ;
  if (answer == caNo || rendering)
    return ;
  CameraGranted = true ;
  start_again () ;
}
#endif

// The picture may be meant for a folder where scenes may not write. The render would then fail as it starts, and its message would tell
// which folder it was but not what to do, so the user is asked first. Name: of the picture, as the options have it.
static void ask_for_picture_folder (const vfeSession& Session, const std::string& Name)
{
  char                  folder [_MAX_PATH] ;
  const size_t          separator = Name.find_last_of ("\\/:") ;

  if (separator == std::string::npos || GetFullPathName (Name.substr (0, separator + 1).c_str (), sizeof (folder) - 1, folder, NULL) >= sizeof (folder) - 1)
    return ;
  appendPathSeparator (folder) ;
  // (into a folder with settings no scene can write, permitted or not: a yes would not help)
  for (const std::string& closed : FoldersClosedToScenes ())
    if (InsideFolder (folder, closed))
      return ;
  if (Session.TestAccessAllowed (Path (std::string (folder) + "x"), true))
    return ;
  if (AskForFolder (main_window, folder, TheFileQueue.Ready (auto_render != 0) ? 60 : 0))
    if (permit_output_folder (folder))
      SetupFrontend () ;
}

// TODO: we have a problem here - if the parse completes very quickly, it's
// possible for the VFE code to process the change to rendering mode before
// we exit start_rendering() [note that the VFE worker thread runs at a higher
// priority than the main UI thread]. as a result, on occasion, the VFE code
// will call the display's Show() method at the same time as we are executing
// display_cleanup(). display_cleanup() can cause the value of the pointer in
// gDisplay to change, and potentially destroy the old one ...
// For that reason display_cleanup() is called before StartRender(), not after it.
static void hdr_render_starts (void) ;

bool start_rendering (bool ignore_source_file)
{
  int                   threadCount = ThreadCount ;
  char                  str [sizeof (command_line)] ;
  char                  path [_MAX_PATH] ;
  char                  file [_MAX_PATH] ;
  vfeSession&           Session (GetSession());

  if (Session.BackendFailed())
  {
    // in an unattended start in the message pane only: nobody would answer the message, and under /EXIT the program ends
    if (UnattendedStart ())
      message_printf ("The render backend has shut down due to an error: please re-start POV-Ray\n") ;
    else
      MessageBox (main_window, "The render backend has shut down due to an error: please re-start POV-Ray", "Error", MB_OK | MB_ICONSTOP) ;
    return false;
  }

#ifdef RTR_SUPPORT
  note_start (ignore_source_file) ;
#endif
  Session.Clear();
  Session.ClearOptions();
  // the pane keeps its history: each render is a block of its own, the previous one closed
  msgmodel_set_max_lines (EditGetMessageMaxLines ()) ;
  msgmodel_render_begin () ;
  RenderPlacementPending () ;
  hdr_render_starts () ;

  if (running_benchmark)
    threadCount = benchmark_threads () ;

  ErrorOccurred = ErrorNotified = false ;
  ErrorMessage.clear() ;
  ErrorFilename.clear() ;
  status_buffer [0] = '\0' ;
  povray_return_code = 0 ;
  rendersleep = false ;
  SleepTimeTotal = 0 ;
  render_anim_count = 0 ;
  rendering_animation = false ;
  stop_rendering = false ;
  was_insert_render = false ;
  first_frame = true ;
  render_width = render_height = 0 ;
  KernelTimeStart = GetCPUTime (true, false) ;
  UserTimeStart = GetCPUTime (false, true) ;
  CPUTimeTotal = KernelTimeTotal = UserTimeTotal = 0 ;
  ClockTimeStart = clock () ;
  SecondCountStart = time (NULL) ;
  SleepTimeTotal = ClockTimeTotal = 0 ;
  status_printf (StatusPPS, "") ;
  say_status_message (StatusRendertime, "") ;
  output_to_file = false ;
  InputFileName.clear();
  LastRenderPercentage = 0;

  SendMessage (StatusPanelItems [IDC_STATUS_PROGRESS].hwnd, PBM_SETPOS, 0, 0) ;

  say_status_message (StatusMessage, "") ;

  PVEnableMenuItem (CM_RENDERSHOW, MF_GRAYED) ;
  update_menu_for_render (true) ;
  ChosenText (toolbar_combobox, SecondaryRenderIniFileSection, sizeof (SecondaryRenderIniFileSection)) ;

  if (!StartInsertRender)
  {
    if (!temp_render_region)
      if (RegionStr [0] != '\0' && strstr (command_line, RegionStr + 1) == NULL)
        RegionStr [0] = '\0' ;
  }

  // the state of the program (window places, the last render's values, the editor's open files) at each render's start
  if (restore_command_line)
  {
    strcpy (str, command_line) ;
    strcpy (command_line, old_command_line) ;
  }
  write_INI_settings (true) ;
  if (restore_command_line)
    strcpy (command_line, str) ;
  EditSaveState () ;

  try
  {
    // set up render options
    vfeRenderOptions opts ;

    // the same files as the window Picture Settings reads
    const RenderFiles files = FilesOfRender (DefaultRenderIniFileName, SecondaryRenderIniFileName, SecondaryRenderIniFileSection, source_file_name) ;

    opts.SetThreadCount (threadCount);
    // a settings folder without povray.ini (a new one given with /INIDIR, say): POV-Ray's built-in defaults hold
    if (!files.Defaults.empty ())
      opts.AddINI (files.Defaults) ;
    else
      wrapped_printf ("No povray.ini in the settings folder: the built-in defaults are used.") ;

    if (AutoAppendPaths || homeInferred)
    {
      sprintf (str, "%sinclude", DocumentsPath) ;
      opts.AddLibraryPath (str);
      opts.AddLibraryPath (FontPath);
    }

    if (!StartInsertRender)
    {
      if (running_demo == 0)
      {
        if (!files.Preset.empty ())
        {
          if (UsingBuiltinPresets ())
            wrapped_printf ("No quickres.ini in the settings folder: the built-in preset '%s' is used.", SecondaryRenderIniFileSection) ;
          else if (SecondaryRenderIniFileSection [0] == '\0')
            wrapped_printf ("Preset INI file is '%s'.", SecondaryRenderIniFileName) ;
          else
            wrapped_printf ("Preset INI file is '%s', section is '%s'.", SecondaryRenderIniFileName, SecondaryRenderIniFileSection) ;
          opts.AddINI (files.Preset) ;
        }

        if (!ignore_source_file && strlen (source_file_name) != 0)
        {
          wrapped_printf ("Preset source file is '%s'.", source_file_name) ;
          splitpath (source_file_name, dir, NULL) ;
          SetCurrentDirectory (dir) ;
          if (!files.Beside.empty ())
          {
            wrapped_printf ("File '%s' exists - merging it.", files.Beside.c_str ()) ;
            opts.AddINI (files.Beside) ;
          }
          // the render's block names the scene from here on, also if the render fails to start
          switch (get_file_type (source_file_name))
          {
            case filePOV :
            case fileINC :
                opts.SetSourceFile (source_file_name);
                msgmodel_render_scene (source_file_name, 0, 0) ;
                break ;

            case fileINI :
                opts.AddINI (source_file_name);
                break ;

            default :
                message_printf ("POV-Ray for Windows doesn't recognize this file type ; assuming POV source.\n") ;
                opts.SetSourceFile (source_file_name);
                msgmodel_render_scene (source_file_name, 0, 0) ;
                break ;
          }
        }
      }

      if (running_benchmark)
      {
        opts.AddINI (demo_ini_name) ;
        opts.SetSourceFile (demo_file_name) ;
        msgmodel_render_scene (demo_file_name, 0, 0) ;
        if (strlen (demo_file_name) != 0)
        {
          splitpath (demo_file_name, dir, NULL) ;
          SetCurrentDirectory (dir) ;
        }
      }
      else
      {
        if (RegionStr [0] != 0)
        {
          if (strstr (command_line, RegionStr) == NULL && strstr (command_line, RegionStr + 1) == NULL)
          {
            if (!running_demo)
              message_printf ("Selected render region is '%s'.\n", RegionStr + 1) ;
            opts.AddCommand (RegionStr);
          }
        }

        if (strlen (command_line))
        {
          if (!running_demo)
            wrapped_printf ("Rendering using command line '%s'.", command_line) ;
          opts.AddCommand (command_line);
        }
      }
    }
    else
    {
      // we are rendering the insert menu
      if (InsertMenuSection >= InsertMenuSections.size())
        throw POV_EXCEPTION_STRING("Insert menu render error - we should be stopped already!");
      int section = InsertMenuSections [InsertMenuSection] ;
      sprintf (str, "Images.ini[%d]", section) ;
      opts.AddINI (str);
    }

    int result = Session.SetOptions (opts) ;
    if (result == vfeNoInputFile)
      throw POV_EXCEPTION_STRING("No source file specified, either directly or via an INI file.");
    else if (result != vfeNoError)
      throw POV_EXCEPTION_STRING (Session.GetErrorString());

    // the scene as the options give it (an INI file can name it), before anything else can fail
    InputFileName = UCS2toASCIIString (Session.GetInputFilename());
    render_width = Session.GetRenderWidth();
    render_height = Session.GetRenderHeight();
    msgmodel_render_scene (InputFileName.c_str (), render_width, render_height) ;

    // TODO FIXME - magic values
    if (opts.GetOptions().TryGetInt(kPOVAttrib_RenderBlockSize, 32) < 4)
      throw POV_EXCEPTION (kParseErr, "Minimum permitted render block size is 4 (+BS4 or Render_Block_Size=4)") ;

    output_to_file = opts.GetOptions().TryGetBool(kPOVAttrib_OutputToFile, true) ;
    if (output_to_file && !StartInsertRender && !UnattendedStart ())
      ask_for_picture_folder (Session, UCS2toASCIIString (opts.GetOptions ().TryGetUCS2String (kPOVAttrib_OutputFile, ""))) ;
    PutStateHKCU("LastRender", "SceneFile", "") ;
    PutStateHKCU("LastRender", "OutputFile", "") ;
    PutStateHKCU("LastRender", "IniOutputFile", "") ;
    PutStateHKCU("LastRender", "IniOutputFile", "") ;

    UseAlpha = Session.GetBoolOption("Output_Alpha", false);
    if (Session.GetBoolOption("Display", true) == false)
      display_cleanup(true);

    if (StartInsertRender)
      status_printf (StatusMessage, "Rendering Insert Menu entry %d of %d", InsertMenuSection + 1, (unsigned int) InsertMenuSections.size()) ;
    else
      status_printf (StatusMessage, "Parsing %s", InputFileName.c_str()) ;

    if (!running_demo && !UnattendedStart ())
    {
      GetCurrentDirectory (sizeof (dir), dir) ;
      PutHKCU("LastRender", "CurrentDirectory", dir) ;
      splitpath ((char *) InputFileName.c_str (), path, file) ;
      PutHKCU("LastRender", "SourceFile", get_full_name (file)) ;
      splitfn (InputFileName.c_str (), NULL, file, NULL) ;
      PutHKCU("LastRender", "SceneFile", file) ;
    }

    // clear the previous render's display (or drop it, if the size has changed) before the render
    // is started, not after: once StartRender() has been called, the VFE worker thread can take
    // the display over or replace it at any moment, and display_cleanup() must not run beside it.
    // (the renders of the Insert menu leave the window of the render before alone, but a picture file's window goes.)
    if (!StartInsertRender || (GetRenderWindow () != NULL && !GetRenderWindow ()->IsRender ()))
      display_cleanup (false) ;

    result = Session.StartRender();
    if (result < 0)
      throw POV_EXCEPTION_CODE (result);
    else if (result > 0)
      throw POV_EXCEPTION_STRING (Session.GetErrorString());
  }
  catch (std::exception& e)
  {
    int errorCode = 0 ;
    if (dynamic_cast<pov_base::Exception *> (&e) != NULL)
    {
      errorCode = dynamic_cast<pov_base::Exception *> (&e)->code() ;
      povray_return_code = errorCode ;
    }
    if (povray_return_code == 0)
      povray_return_code = -1 ;
    ErrorOccurred = true ;
    PVEnableMenuItem (CM_RENDERSHOW, MF_ENABLED) ;
    update_menu_for_render (false) ;
    if (restore_command_line)
    {
      strcpy (command_line, old_command_line) ;
      SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (UINT_PTR) command_line) ;
      restore_command_line = false ;
    }

    // make sure any outstanding messages are processed
    ProcessSession();

    EditShowMessages (true) ;

    if (ErrorNotified == false)
    {
      sprintf (str, "Failed to start render: %s", e.what()) ;
      say_status_message (StatusMessage, str) ;
      message_printf ("%s\n", str) ;
    }
    // no message box in an unattended start (/EXIT, /DEMO, /BENCHMARK): nobody may be there to dismiss it
    if (!UnattendedStart () && errorCode != kCannotOpenFileErr && errorCode != kParseErr && errorCode != kOutOfMemoryErr)
    {
      sprintf (str, "Failed to set render options (%s).\nSee message pane for more details.", e.what()) ;
      MessageBox (main_window, str, "Error", MB_OK | MB_ICONSTOP) ;
    }

    if (ErrorFilename.empty() == false)
      EditShowParseError (ErrorFilename.c_str(), ErrorMessage.c_str(), ErrorLine, ErrorCol) ;
    if (parse_error_sound_enabled)
    {
      PlaySound (parse_error_sound, NULL, SND_NOWAIT | SND_ASYNC | SND_NODEFAULT) ;
      // not in an unattended start: under /EXIT nobody would answer the message, and the program would not end
      if (!running_demo && !UnattendedStart ())
        FeatureNotify ("ParserErrorSound",
                        "POV-Ray - Parse Error Sound",
                        "You can change the sound played upon parse errors "
                        "from the Render Menu.\n\n"
                        "Click Help for more information.",
                        "sounds", false) ;
    }
    buffer_message (mDivider, "\n") ;
    msgmodel_render_end (roFailed, 0) ;
    EditShowMessages (true) ;

    // what kind of render it was: render_stopped () takes that back, but it is not called for one that has not started
    if (running_demo || running_benchmark)
    {
      _unlink (demo_file_name) ;
      _unlink (demo_ini_name) ;
    }
    running_demo = running_benchmark = StartInsertRender = rendering_insert_menu = no_status_output = false ;
    if (demo_mode || benchmark_mode)            // started from the command line for this render alone
      PostQuitMessage (povray_return_code) ;
    return (false) ;
  }

  if (!StartInsertRender)
  {
    if (MenuBarDraw)
    {
      DrawMenuBar (main_window) ;
      MenuBarDraw = false ;
    }
    bool show = EditShowMessages (true) ;
    CalculateClientWindows (true) ;
    if (show)
      ShowWindow (message_window, SW_SHOW) ;
    PutStateHKCU ("Info", "Rendering", 1) ;
  }

  currentX = seconds_for_last_line = -1 ;
  message_printf ("Rendering with %d thread%s.\n", threadCount, threadCount > 1 ? "s" : "") ;

  if (GetRenderWindow())
    GetRenderWindow()->SetRenderState (true);

  ExternalEvent (EventStartRendering, 0) ;

  set_render_priority (render_priority) ;

  // FIXME - ought to wait for the render to start here
  rendering = true ;
  // the render shown under the text of a pane follows the picture while it renders; this render is the job in hand
  UnderlayRenderStarted (InputFileName.c_str ()) ;
  // StartProfile () ;

  return (true) ;
}

// the render's block in the message pane gets its outcome: the elapsed time, or failed or cancelled
static void end_render_block (bool success)
{
  if (success && !ErrorOccurred)
    msgmodel_render_end (roCompleted, (double) ClockTimeTotal / CLOCKS_PER_SEC) ;
  else
    msgmodel_render_end (stop_rendering ? roCancelled : roFailed, 0) ;
}

#ifdef RTR_SUPPORT
// called by the video capture code on any thread: hand the text to the GUI thread
static void VideoCaptureNote (const std::string& text)
{
  char *copy = _strdup (text.c_str ()) ;
  if (copy != NULL && (main_window == NULL || !PostMessage (main_window, VIDEO_CAPTURE_NOTE_MESSAGE, 0, (LPARAM) copy)))
    free (copy) ;
}
#endif

////////////////////////////////////////////////////////////////////////////////////////
//
// HDR in the render window (pvhdr.cpp): its two settings and its two messages
//
////////////////////////////////////////////////////////////////////////////////////////

// The two HDR messages: the first-use message (the first time a picture was shown in HDR) and the offer to limit
// highlights (at the end of a render that showed them). Each waits while it is due: the first-use message till the
// end of a render, and both, half a second at a time, while a message box would be in the way (hdr_may_ask ()).
static bool             hdr_notice_due ;
static bool             hdr_offer_due ;
static double           hdr_offer_headroom ;
static UINT_PTR         hdr_message_timer ;

// Options > Render Window > HDR Display (and the render window's menus): checked and greyed as the settings are
static void hdr_menus (void)
{
  UINT limit = RenderwinHdrLimit == 2 ? CM_RENDERHDR2 : RenderwinHdrLimit == 4 ? CM_RENDERHDR4 :
               RenderwinHdrLimit == 8 ? CM_RENDERHDR8 : CM_RENDERHDRMAX ;

  PVCheckMenuRadioItem (CM_RENDERHDRAUTO, CM_RENDERHDROFF, RenderwinHdr == HdrAutomatic ? CM_RENDERHDRAUTO : CM_RENDERHDROFF) ;
  PVCheckMenuRadioItem (CM_RENDERHDRMAX, CM_RENDERHDR2, limit) ;
  for (int id = CM_RENDERHDRMAX ; id <= CM_RENDERHDR2 ; id++)
    PVEnableMenuItem (id, RenderwinHdr == HdrAutomatic ? MF_ENABLED : MF_GRAYED) ;
}

// a setting changed (and saved): the render window shows its picture as it now says
static void hdr_apply (void)
{
  HWND hwnd = GetRenderwinHandle () ;

  hdr_menus () ;
  HdrSettings (RenderwinHdr, RenderwinHdrLimit) ;
  // the monitors looked at as the setting now has it (and how often they are looked at again)
  WinLegacyDisplay::DisplayChanged () ;
  if (hwnd != NULL)
    PovInvalidateRect (hwnd, NULL, false) ;
}

static void hdr_messages (void) ;

static VOID CALLBACK hdr_messages_retry (HWND, UINT, UINT_PTR id, DWORD)
{
  KillTimer (NULL, id) ;
  hdr_message_timer = 0 ;
  hdr_messages () ;
}

// Whether a message box may open now: not inside a menu (the menu bar's, a system menu or a popup menu), a move or
// size loop, nor while the mouse is captured (a drag of the render window onto an HDR monitor shows the first picture
// in HDR while the button is still held), nor while a modal box of the program's is up (the main window is disabled)
static bool hdr_may_ask (void)
{
  GUITHREADINFO         gui ;

  memset (&gui, 0, sizeof (gui)) ;
  gui.cbSize = sizeof (gui) ;
  if (GetGUIThreadInfo (GetCurrentThreadId (), &gui) &&
      (gui.flags & (GUI_INMENUMODE | GUI_INMOVESIZE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) != 0)
    return (false) ;
  return (GetCapture () == NULL && IsWindowEnabled (main_window)) ;
}

// The HDR messages that are due, if they may be shown now; else half a second later. Never during a render (its end
// shows them) and never in an unattended start.
static void hdr_messages (void)
{
  if (UnattendedStart () || running_demo || demo_mode || benchmark_mode)
  {
    hdr_notice_due = hdr_offer_due = false ;
    return ;
  }
  if ((!hdr_notice_due && !hdr_offer_due) || rendering)
    return ;
  if (!hdr_may_ask ())
  {
    if (hdr_message_timer == 0)
      hdr_message_timer = SetTimer (NULL, 0, 500, hdr_messages_retry) ;
    return ;
  }
  if (hdr_notice_due)
  {
    // what it means and where to switch it off or limit it
    hdr_notice_due = false ;
    FeatureNotify ("HdrDisplay",
                   "POV-Ray - HDR Display",
                   "This monitor is in HDR mode, so the render window shows pictures in high dynamic range: up to "
                   "white they look as before, and highlights brighter than white are shown brighter.\n\n"
                   "To switch this off, or to limit how bright highlights are shown, use HDR Display in "
                   "Options > Render Window or in the render window's right-click menu.",
                   "Render Window Menu",
                   true) ;
    hdr_messages () ;
    return ;
  }
  // the offer to limit the highlights, unless they are limited by now (once, unless the user asks for it again)
  hdr_offer_due = false ;
  if (RenderwinHdr != HdrAutomatic || RenderwinHdrLimit != 0 || GetDontShowAgain ("HdrBrightHighlights"))
    return ;
  int limit = HdrBrightPrompt (hdr_offer_headroom) ;
  if (limit > 0)
  {
    RenderwinHdrLimit = limit ;
    PutHKCU ("RenderWindow", "HDRHighlights", RenderwinHdrLimit) ;
    hdr_apply () ;
  }
}

// A render starts: an offer still waiting was about the picture before; what failed for that picture may work for
// this one; and whether a monitor is in HDR mode (so whether the picture is kept as floats) is looked at now
static void hdr_render_starts (void)
{
  hdr_offer_due = false ;
  HdrRenderStarts () ;
  WinLegacyDisplay::DisplayChanged () ;
}

// The end of a render: the first-use message if it is due, then, if the render showed highlights above white in HDR
// while nothing limits them, the offer to limit them
static void hdr_render_ended (void)
{
  double                headroom ;
  HWND                  hwnd = GetRenderwinHandle () ;

  // The picture's last pixels may be waiting to be painted (WM_PAINT comes only once the queue is empty): the whole
  // picture is shown now, so that a highlight among them counts as shown.
  if (hwnd != NULL && HdrPresenting (hwnd))
  {
    InvalidateRect (hwnd, NULL, FALSE) ;
    UpdateWindow (hwnd) ;
  }
  if (HdrShownBright (&headroom) && RenderwinHdr == HdrAutomatic && RenderwinHdrLimit == 0 && headroom > 2.0 &&
      !GetDontShowAgain ("HdrBrightHighlights"))
  {
    hdr_offer_due = true ;
    hdr_offer_headroom = headroom ;
  }
  hdr_messages () ;
}

// The render shown under the text of a pane (pvunderlaygui.h): the files the render session has read, copied under
// the session's lock (the render may be adding to them), and the status line's message part.
void UnderlayReadFiles (std::set<std::string> *Files)
{
  if (Files == NULL)
    return ;
  vfeWinSession::FilenameSet files (GetSession ().CopyReadFiles ()) ;
  Files->clear () ;
  for (vfeWinSession::FilenameSet::const_iterator it = files.begin () ; it != files.end () ; ++it)
    Files->insert (std::string (it->c_str ())) ;
}

void UnderlayShowRenderWindow (void)
{
  if (GetRenderWindow () != NULL && !IsWindowVisible (GetRenderwinHandle ()))
  {
    // in front of the others, but the keyboard stays where it is
    SetWindowPos (GetRenderwinHandle (), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW) ;
    UnderlayRenderWindowShownOrHidden () ;
    PVEnableMenuItem (CM_RENDERSHOW, MF_GRAYED) ;
    PVEnableMenuItem (CM_RENDERCLOSE, MF_ENABLED) ;
  }
}

bool UnderlayRenderWindowVisible (void)
{
  return (GetRenderWindow () != NULL && GetRenderWindow ()->IsRender () && IsWindowVisible (GetRenderwinHandle ())) ;
}

void UnderlayHideRenderWindow (void)
{
  if (GetRenderWindow () != NULL)
    GetRenderWindow ()->Hide () ;
}

std::string UnderlayStatusText (void)
{
  char        str [512] ;

  if (StatusWindow == NULL)
    return (std::string ()) ;
  if (LOWORD (SendMessage (StatusWindow, SB_GETTEXTLENGTH, StatusMessage, 0)) >= sizeof (str))
    return (std::string ("?")) ;
  str [0] = '\0' ;
  SendMessage (StatusWindow, SB_GETTEXT, StatusMessage, (LPARAM) str) ;
  return (std::string (str)) ;
}

void UnderlaySetStatusText (const char *Text)
{
  if (StatusWindow != NULL)
    say_status_message (StatusMessage, Text != NULL ? Text : "") ;
}

void render_stopped (void)
{
  char            *s ;
  char            str [4096] ;
  vfeWinSession&  Session (GetSession());

  run_renderer = false ;
  rendering = false ;
  // the render shown under the text of a pane: the finished picture, and no more following
  UnderlayRenderStopped () ;
  status_buffer[0] = '\0' ;
  delay_next_status = 0 ;
  SetStatusPanelItemText (IDC_STATUS_DATA_FRAME, "N/A") ;
  SendMessage (StatusPanelItems [IDC_STATUS_PROGRESS].hwnd, PBM_SETPOS, 0, 0) ;
  bool success = Session.Succeeded();

  if (message_output_x > 0)
    buffer_message (mIDE, "\n") ;

#ifdef RTR_SUPPORT
  // release any camera the render used (its light goes off), and say how it went
  std::vector<std::string> captureReport ;
  StopVideoCapture (captureReport) ;
  for (size_t i = 0 ; i < captureReport.size () ; i++)
    message_printf ("%s\n", captureReport [i].c_str ()) ;
#endif

  s = EditGetFilename(true) ;
  if (s != NULL && *s != '\0')
  {
    sprintf (str, "POV-Ray - %s", s) ;
    SetCaption (str) ;
  }
  else
    SetCaption ("POV-Ray for Windows") ;

  if ((!success || ErrorOccurred) && povray_return_code == 0)
    povray_return_code = -1 ;
  PrintRenderTimes (true, !ErrorOccurred && !stop_rendering) ;
  ExternalEvent (EventStopRendering, povray_return_code) ;

  // EndProfile () ;

  if (restore_command_line && !rendering_insert_menu)
  {
    strcpy (command_line, old_command_line) ;
    SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
    restore_command_line = false ;
  }

  if (rendering_insert_menu)
  {
    if (InsertMenuSection < InsertMenuSections.size() - 1 && !(stop_rendering || quit))
    {
      wrapped_printf ("Completed rendering Insert Menu section %d. result = %d", InsertMenuSections [InsertMenuSection++], povray_return_code) ;
      end_render_block (success) ;
      StartInsertRender = true ;
      return ;
    }
    StartInsertRender = rendering_insert_menu = no_status_output = false ;
    was_insert_render = true ;
  }
  else if (running_benchmark || running_demo)
  {
    if (running_benchmark == false)
    {
      strcpy (command_line, old_command_line) ;
      restore_command_line = false ;
    }
    _unlink (demo_file_name) ;
    _unlink (demo_ini_name) ;
    running_benchmark = running_demo = false ;
    if (benchmark_mode) // only applies to benchmarks started from the command-line
      PostQuitMessage (0) ;
    if (demo_mode)
    {
      PovMessageBox ("Demonstration completed. POV-Ray will now exit.", "Finished test run", MB_ICONINFORMATION) ;
      PostQuitMessage (0) ;
    }
  }
  end_render_block (success) ;

  PutStateHKCU("Info", "Rendering", 0U) ;
  set_render_priority (CM_RENDERPRIORITY_NORMAL) ;

  if (quit != 0 || exit_after_render)
  {
    DestroyWindow (main_window) ;
    return ;
  }

  WinDisplay *rw = GetRenderWindow();
  if (rw != NULL)
  {
    rw->SetCaption ("POV-Ray Render Window");
    rw->SetRenderState (false);
    if (render_auto_close)
      rw->Hide();
  }
  if (main_window_hidden)
    TaskBarModifyIcon (main_window, 0, "POV-Ray (Restore: DblClk ; Menu: Mouse2)") ;
  InvalidateRect (statuspanel, NULL, false) ;

  // the first time the new default moved the render window from where the user had it: say so, once the render is over
  if (RenderwinPlacementAdvice && !running_demo && !demo_mode && !benchmark_mode)
  {
    RenderwinPlacementAdvice = false ;
    FeatureNotify ("RenderwinPlacement",
                   "POV-Ray - Render Window",
                   "The render window now opens beside the main window, on the side with more room, at the first "
                   "render after POV-Ray starts.\n\nTo choose the side, or to have it open where you last left it, "
                   "use Options > Render Window > Position.",
                   "Render Window Menu",
                   true) ;
  }

  // HDR: the first time a picture was shown in it, and the first bright picture shown in it
  hdr_render_ended () ;

  if (success == true && ErrorOccurred == false)
  {
    if (render_complete_sound_enabled)
    {
      PlaySound (render_complete_sound, NULL, SND_ASYNC | SND_NODEFAULT) ;
      if (!running_demo && !demo_mode && !benchmark_mode)
        FeatureNotify ("RenderCompleteSound",
                      "POV-Ray - Render Complete Sound",
                      "You can change the sound played upon completion of rendering "
                      "from the Render Menu.\n\nIt is also possible to tell POV-Ray "
                      "for Windows to do other things when a render stops (such as "
                      "display a message or exit.)",
                      "sounds", false) ;
    }
    say_status_message (StatusMessage, "") ;
    EditShowMessages (false) ;
    CalculateClientWindows (false) ;
    // with files in the queue the next one starts now, and this comes after the last: a message would hold them up
    if (UnattendedStart () || !TheFileQueue.Ready (auto_render != 0))
      switch (on_completion)
      {
        case CM_COMPLETION_EXIT :
             // as when the user closes the window: the program asks about texts that are not saved
             PostMessage (main_window, WM_CLOSE, 0, 0) ;
             break ;

        case CM_COMPLETION_MESSAGE :
             // not in an unattended start: /DEMO and /BENCHMARK reach this after their render (/EXIT has ended above),
             // and the demonstration has its own closing message
             if (!UnattendedStart ())
               PovMessageBox ("Render completed", "Message from POV-Ray for Windows", MB_ICONINFORMATION) ;
             break ;
      }
    if (!running_demo && !demo_mode && !benchmark_mode && !rendering_insert_menu && !running_benchmark && !was_insert_render)
    {
      string ofn = UCS2toASCIIString (Session.GetOutputFilename());
      if (output_to_file && ofn.size () != 0)
      {
        sprintf (str, "Output -> '%s'", ofn.c_str ()) ;
        say_status_message (StatusMessage, str) ;
        //buffer_stream_message (mIDE, str) ;
        sprintf (str, "Your output file has been written to the following location:\n\n"
                      "  %s\n\n"
                      "Press F1 to learn more about how to control where files are written.",
                      ofn.c_str ()) ;
        FeatureNotify ("OutputFileLocation", "POV-Ray - Output File Notification", str, "Output_File_Name", false) ;
        PutHKCU("LastRender", "OutputFile", ofn.c_str ()) ;
      }
      else
      {
        if (!running_benchmark)
        {
            FeatureNotify ("OutputFileOff",
                           "POV-Ray - No Output File",
                           "A render has completed but file output was turned off. No file "
                           "was written.\n\nPress F1 for help on output file control.",
                           "Output_To_File",
                           false) ;
        }
      }
    }
  }
  else
  {
    if (ErrorNotified == false && ErrorMessage.empty() == false)
      say_status_message (StatusMessage, ErrorMessage.c_str()) ;
    else if (stop_rendering)
      say_status_message (StatusMessage, "Render canceled by user") ;
    else
      say_status_message (StatusMessage, "Render failed") ;
    if (ErrorFilename.empty() == false)
      EditShowParseError (ErrorFilename.c_str(), ErrorMessage.c_str(), ErrorLine, ErrorCol) ;
    if (stop_rendering)
    {
      if (render_error_sound_enabled)
      {
        PlaySound (render_error_sound, NULL, SND_ASYNC | SND_NODEFAULT) ;
        if (!running_demo && !demo_mode && !benchmark_mode)
          FeatureNotify ("RenderErrorSound",
                        "POV-Ray - Render Stopped Sound",
                        "You can change the sound played upon render errors/cancellation "
                        "from the Render Menu.",
                        "sounds", false) ;
      }
    }
    else
    {
      if (parse_error_sound_enabled)
      {
        PlaySound (parse_error_sound, NULL, SND_NOWAIT | SND_ASYNC | SND_NODEFAULT) ;
        if (!running_demo && !demo_mode && !benchmark_mode)
          FeatureNotify ("ParserErrorSound",
                        "POV-Ray - Parse Error Sound",
                        "You can change the sound played upon parse errors "
                        "from the Render Menu.\n\n"
                        "Click Help for more information.",
                        "sounds", false) ;
      }
    }
#ifdef RTR_SUPPORT
    // (the last thing here: a yes starts the next render; the queue waits for the answer, see WinMain)
    if (TheCameraPermission.AskUser (false, stop_rendering, UnattendedStart ()))
      PostMessage (main_window, CAMERA_QUESTION_MESSAGE, 0, 0) ;
#endif
  }

  // update the mapping of included files to source files
  const vfeWinSession::FilenameSet& rf = Session.GetReadFiles();
  for (vfeWinSession::FilenameSet::const_iterator it = rf.begin(); it != rf.end(); it++)
  {
    if (_stricmp(it->c_str(), InputFileName.c_str()) == 0)
      continue;
    if (is_non_primary_file(it->c_str()))
    {
      FileType ft = get_file_type(it->c_str());
      if (ft < fileFirstImageType || ft > fileLastImageType)
      {
        pair<map<string, string>::iterator, bool> result = IncludeToSourceMap.insert(pair<string, string> (*it, InputFileName));
        if (result.second == false)
          result.first->second = InputFileName;
      }
    }
  }
}

UINT WINAPI ofn_hook_fn (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         SetupExplorerDialog (hwnd) ;
         break ;
  }
  return (false) ;
}

void init_ofn (OPENFILENAME *ofn, HWND hWnd, char *title, char *name, int maxlen, char *lastPath, char *defaultExt)
{
  ofn->lStructSize = sizeof (OPENFILENAME) ;
  ofn->hwndOwner = hWnd ;
  ofn->hInstance = hInstance ;
  ofn->lpstrCustomFilter = NULL ;
  ofn->nMaxCustFilter = 0 ;
  ofn->nFilterIndex = 1 ;
  ofn->lpstrTitle = title ;
  ofn->lpstrFile = name ;
  ofn->nMaxFile = maxlen ;
  ofn->lpstrFileTitle = NULL ;
  ofn->nMaxFileTitle = 0 ;
  ofn->lpstrInitialDir = lastPath ;
  ofn->Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR ;
  if (IsW95UserInterface)
    ofn->Flags |= OFN_EXPLORER ;
  ofn->nFileOffset = 0 ;
  ofn->nFileExtension = 0 ;
  ofn->lpstrDefExt = defaultExt ;
  ofn->lCustData = 0L ;
  ofn->lpfnHook = NULL ;
  ofn->lpTemplateName = NULL ;
}

char *file_open (HWND hWnd)
{
  int           result ;
  OPENFILENAME  ofnTemp ;
  static char   name [_MAX_PATH] ;

  strcpy (name, lastRenderName) ;
  validatePath (lastRenderPath) ;
  init_ofn (&ofnTemp, hWnd, "Render File", name, sizeof (name), lastRenderPath, "pov") ;
  ofnTemp.lpstrFilter = "POV source and INI (*.pov;*.ini)\0*.pov;*.ini\0POV files (*.pov)\0*.pov\0INI files (*.ini)\0*.ini\0Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0" ;
  if ((result = ChooseOpenName (&ofnTemp)) != 0)
  {
    strcpy (lastRenderPath, name) ;
    // this removes the name AND the trailing '\' [which is what we want]
    lastRenderPath [ofnTemp.nFileOffset - 1] = '\0' ;
    validatePath (lastRenderPath) ;
    strcpy (lastRenderName, name + ofnTemp.nFileOffset) ;
  }
  return (result ? name : NULL) ;
}

void DragFunction (HDROP handle)
{
  int         cFiles ;
  int         i ;
  char        szFile [_MAX_PATH] ;
  std::wstring picture ;
  std::vector<std::wstring> not_usable ;

  cFiles = DragQueryFile (handle, -1, NULL, 0) ;
  if (rendering)
    message_printf ("\n") ;
  for (i = 0 ; i < cFiles ; i++)
  {
    const std::wstring wide = DroppedName (handle, i) ;
    std::string name ;
    const bool usable = NameInCodePage (wide, name) ;
    if (IsPictureFile (name.c_str ()))
    {
      // for the render window, the first of them (that takes a name with any characters)
      if (picture.empty ())
        picture = wide ;
      continue ;
    }
    if (!usable)
    {
      not_usable.push_back (wide) ;
      continue ;
    }
    if (name.length () >= sizeof (szFile))
    {
      message_printf ("A dropped file was not opened: its name is too long (%d characters).\n", (int) name.length ()) ;
      continue ;
    }
    strcpy (szFile, name.c_str ()) ;
    // a scene or an INI file goes where the user has set; every other file, also one that scenes include, to an
    // extension that takes it or else into the editor
    if (drop_choice != dcOpenInEditor && !is_non_primary_file (szFile))
    {
      bool at_once = drop_choice == dcRenderAtOnce ;
      if (!TheFileQueue.Add (szFile, at_once))
        wrapped_printf ("The file queue is full: file '%s' was not added.", szFile) ;
      else if (!at_once)
        wrapped_printf ("File '%s' is number %d in the file queue.", szFile, TheFileQueue.Count ()) ;
      else if (rendering)
        wrapped_printf ("File '%s' will be rendered after the current render.", szFile) ;
    }
    else if (!ExternalDragFunction (szFile, dfRealDrop))
    {
      if ((EditGetFlags () & EDIT_CAN_OPEN) == 0)
      {
        say_status_message (StatusMessage, "Cannot open dropped file - max editor count reached") ;
        message_printf ("Cannot open dropped file - max editor count reached\n") ;
      }
      else
        EditOpenFile (szFile) ;
    }
  }
  if (rendering)
    message_printf ("\n") ;
  DragFinish (handle) ;
  SayNotUsable (main_window, not_usable) ;
  if (!picture.empty ())
  {
    ShowPictureFile (picture.c_str (), main_window) ;
    if (cFiles == 1)
      return ;                                      // nothing for the queue, and the note below is about scenes
  }
  update_queue_status (true) ;
  FeatureNotify ("DropFiles",
                 "POV-Ray - Drag and Drop",
                 "A scene or an INI file that you drop on POV-Ray can be opened in the "
                 "editor, rendered at once, or put into the file queue. You choose which "
                 "under Options > Opening and Saving. A picture is shown in the render "
                 "window, and any other file opens in the editor.\n\nPress F1 for more "
                 "information.",
                 "drag and drop",
                 true) ;
}

// Shows in the menu what happens to files that are dropped on the window.
static void drop_menus (void)
{
  PVCheckMenuItem (CM_DROPRENDERER, drop_choice == dcRenderAtOnce ? MF_CHECKED : MF_UNCHECKED) ;
  PVCheckMenuItem (CM_DROPEDITOR, drop_choice == dcOpenInEditor ? MF_CHECKED : MF_UNCHECKED) ;
  PVCheckMenuItem (CM_DROPQUEUE, drop_choice == dcIntoQueue ? MF_CHECKED : MF_UNCHECKED) ;
}

// The user has chosen a size from the list on the toolbar. Options in the line that set the same would undo that, so they go; the size
// that the window Picture Settings has written there before, for instance.
static void size_over_line (void)
{
  char                  *own = restore_command_line ? old_command_line : command_line ;      // (a demo that renders has its own in the line)
  OptionLine            line (own) ;
  const RenderFiles     files = FilesOfRender (DefaultRenderIniFileName, SecondaryRenderIniFileName, SecondaryRenderIniFileSection, "") ;
  const std::string     gone = ChoiceOverLine (files.Preset, line) ;

  if (gone.empty ())
    return ;
  strcpy (own, line.Text ().c_str ()) ;                                                     // (shorter than it was)
  if (own == command_line)
    SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
  status_printf (StatusMessage, "The size from the list is used now. Taken out of the options: %s", gone.c_str ()) ;
}

// Renders the first file of the queue. It leaves the queue before the render starts, in the settings file too: when the
// program ends during that render, it goes on with the next file, not with the one that may have been the reason.
static void render_from_queue (void)
{
  std::string           file = TheFileQueue.Take () ;

  update_queue_status (true) ;
  if (file.length () >= sizeof (source_file_name))
  {
    message_printf ("A file of the queue was not rendered: its name is too long (%d characters).\n", (int) file.length ()) ;
    return ;
  }
  strcpy (source_file_name, file.c_str ()) ;
  splitpath (source_file_name, dir, NULL) ;
  SetCurrentDirectory (dir) ;
  if (!ExternalDragFunction (source_file_name, dfRenderFileQueue))
    start_rendering (false) ;
}

void WIN_Debug_Log (unsigned int from, const char *msg)
{
  if (debugging)
    OutputDebugString (msg) ;
}

#if !POV_RAY_IS_OFFICIAL
// The libraries of the editor, for the start-up text; those of the renderer are listed by each render. Each brings its
// version along in a file: 569 stands for 5.6.9.
static std::string EditorLibraries (void)
{
  static const int      scintilla =
#include "../libraries/scintilla/version.txt"
  ;
  static const int      lexilla =
#include "../libraries/lexilla/version.txt"
  ;
  char                  str [128] ;

  sprintf (str, "Scintilla %d.%d.%d and Lexilla %d.%d.%d, Copyright 1998-2021 Neil Hodgson", scintilla / 100, scintilla / 10 % 10, scintilla % 10,
           lexilla / 100, lexilla / 10 % 10, lexilla % 10) ;
  return (str) ;
}

void WIN_PrintOtherCredits (void)
{
  char        *s = DISTRIBUTION_MESSAGE_2 ;

  while (*s == ' ' || *s == '\t')
    s++ ;
  message_printf ("This is an UNSUPPORTED UNOFFICIAL COMPILE by %s.\n", s) ;
}
#endif

void PovMessageBox (const char *message, char *title, UINT icon)
{
  MessageBox (main_window, message, title, icon) ;
}

void detect_graphics_config (void)
{
  HDC   hdc ;

  hdc = GetDC (NULL) ;
  screen_depth = GetDeviceCaps (hdc, BITSPIXEL) ;
  render_bitmap_depth = (GetDeviceCaps (hdc, BITSPIXEL) > 8 && renderwin_8bits == 0) ? 24 : 8 ;
  screen_width = GetDeviceCaps (hdc, HORZRES) ;
  screen_height = GetDeviceCaps (hdc, VERTRES) ;
  system_dpi = DpiForSystem () ;
  if (GetSystemMetrics (SM_CMONITORS) > 1)
  {
    screen_origin_x = GetSystemMetrics (SM_XVIRTUALSCREEN) ;
    screen_origin_y = GetSystemMetrics (SM_YVIRTUALSCREEN) ;
    virtual_screen_width = GetSystemMetrics (SM_CXVIRTUALSCREEN) ;
    virtual_screen_height = GetSystemMetrics (SM_CYVIRTUALSCREEN) ;
  }
  else
  {
    screen_origin_x = screen_origin_y = 0 ;
    virtual_screen_width = screen_width ;
    virtual_screen_height = screen_height ;
  }
  ReleaseDC (NULL, hdc) ;
}

// Clear the system palette when we start to ensure an identity palette mapping
void clear_system_palette (void)
{
  int         Counter ;
  HDC         ScreenDC ;
  LogPal      Palette = { 0x300, 256 } ;
  HPALETTE    ScreenPalette ;

  // Reset everything in the system palette to black
  for (Counter = 0 ; Counter < 256 ; Counter++)
  {
    Palette.pe [Counter].peRed = 0 ;
    Palette.pe [Counter].peGreen = 0 ;
    Palette.pe [Counter].peBlue = 0 ;
    Palette.pe [Counter].peFlags = PC_NOCOLLAPSE ;
  }

  // Create, select, realize, deselect, and delete the palette
  ScreenDC = GetDC (NULL) ;
  ScreenPalette = CreatePalette ((LOGPALETTE *) &Palette) ;
  if (ScreenPalette)
  {
    ScreenPalette = SelectPalette (ScreenDC, ScreenPalette, false) ;
    RealizePalette (ScreenDC) ;
    ScreenPalette = SelectPalette (ScreenDC, ScreenPalette, false) ;
    DeleteObject (ScreenPalette) ;
  }
  ReleaseDC (NULL, ScreenDC) ;
}

void CalculateClientWindows (bool redraw)
{
  RECT        rect ;

  GetClientRect (main_window, &rect) ;
  rect.bottom -= toolheight + statusheight ;
  SetEditorPosition (0, toolheight, rect.right, rect.bottom) ;
}

// handle a WM_CHAR message destined for the toolbar commandline edit control.
// return true if the message is to be discarded.
bool handle_toolbar_cmdline (UINT wParam, UINT lParam)
{
  if (wParam == VK_RETURN)
  {
    SendMessage (main_window, WM_COMMAND, CM_FILERENDER, 0) ;
    return (true) ;
  }
  if (wParam == VK_ESCAPE)
  {
    EditSetFocus () ;
    return (true) ;
  }
  if (wParam == 0x01) // ctrl-a
  {
    SendMessage(toolbar_cmdline, EM_SETSEL, 0, -1);
    return (true) ;
  }
  return (false) ;
}

void SetupStatusPanel (HWND hDlg)
{
  int                   max = 0 ;
  int                   ypos = 0;
  char                  str [256] ;
  RECT                  rect ;
  StatusPanelItem       item ;

  GetWindowRect (hDlg, &rect) ;
  int x = rect.left ;
  int y = rect.top ;
  int width = rect.right - rect.left + 1 ;
  int height = rect.bottom - rect.top + 1 ;
  for (int id = IDC_STATUS_LABEL_FIRST ; id <= IDC_STATUS_ID_LAST ; id++)
  {
    item.id = id ;
    item.hwnd = GetDlgItem (hDlg, id) ;
    if (item.hwnd == NULL)
      continue ;
    if (id <= IDC_STATUS_DATA_LAST)
    {
      GetWindowText (item.hwnd, str, sizeof (str)) ;
      HDC hdc = GetDC (item.hwnd) ;
      HFONT hFont = (HFONT) SendMessage (item.hwnd, WM_GETFONT, 0, 0) ;
      HFONT oldFont = (HFONT) SelectObject (hdc, hFont) ;
      GetTextExtentPoint32 (hdc, str, (int) strlen (str), &item.size) ;
      SelectObject (hdc, oldFont) ;
      ReleaseDC (GetDlgItem (hDlg, id), hdc) ;
      if (id <= IDC_STATUS_LABEL_LAST)
        if (item.size.cx > max)
          max = item.size.cx ;
    }
    else
    {
      GetClientRect (item.hwnd, &rect) ;
      item.size.cx = rect.right ;
      item.size.cy = rect.bottom ;
    }
    StatusPanelItems [id] = item ;
  }
  for (int id = IDC_STATUS_LABEL_FIRST; id <= IDC_STATUS_LABEL_LAST ; id++)
  {
    item = StatusPanelItems [id] ;
    if (item.hwnd == NULL)
      continue ;
    MoveWindow (item.hwnd, 2, ypos, max + 2, item.size.cy, false) ;
    item = StatusPanelItems [id + IDC_STATUS_DATA_FIRST] ;
    MoveWindow (item.hwnd, max + 7, ypos, width - max - 8, item.size.cy, false) ;
    if (id >= IDC_STATUS_DATA_FIRST)
      SetWindowText (item.hwnd, "") ;
    ypos += item.size.cy ;
  }
  item = StatusPanelItems [IDC_STATUS_PROGRESS] ;

  if (height - ypos > 6)
  {
      // there's at least six rows available, so we show the progress bar
      item.size.cy = height - ypos - 1;
      MoveWindow (item.hwnd, 2, ypos + 1, width - 2, item.size.cy, false) ;
      ShowWindow (item.hwnd, SW_SHOW) ;     // it may have been hidden at another DPI
  }
  else
  {
      // not enough room for progress bar: hide it
      ShowWindow(item.hwnd, SW_HIDE);
  }
}

void SetStatusPanelItemText (int id, LPCSTR format, ...)
{
  char                  str [2048] ;
  va_list               arg_ptr ;

  va_start (arg_ptr, format) ;
  vsprintf (str, format, arg_ptr) ;
  va_end (arg_ptr) ;
  SetWindowText (StatusPanelItems [id].hwnd, str) ;
}

/**************************************************************************************/
/*                                  WINDOW PROCEDURES                                 */
/**************************************************************************************/

// the main window's DPI changed (WM_DPICHANGED under Per Monitor v2).
// Every pixel size the host and the editor set themselves is redone for the new DPI; the render window is not
// touched.
void OnMainDpiChanged (int dpi, const RECT *suggested)
{
  RECT        rect ;

  if (dpi <= 0 || main_window == NULL)
    return ;
  main_dpi = dpi ;
  if (suggested != NULL)
    SetWindowPos (main_window,
                  NULL,
                  suggested->left,
                  suggested->top,
                  suggested->right - suggested->left,
                  suggested->bottom - suggested->top,
                  SWP_NOZORDER | SWP_NOACTIVATE) ;
  rebuild_list_font () ;
  apply_toolbar_dpi (dpi) ;
  if (StatusWindow != NULL)
  {
    SendMessage (StatusWindow, WM_SIZE, 0, 0) ;
    GetClientRect (StatusWindow, &rect) ;
    statusheight = rect.bottom - rect.top ;
    ResizeStatusBar (StatusWindow) ;
  }
  EditDpiChanged (dpi) ;
  if (use_toolbar && rebar_window != NULL)
  {
    GetClientRect (main_window, &rect) ;
    SendMessage (rebar_window, WM_SIZE, 0, MAKELPARAM (rect.right, rect.bottom)) ;
    GetClientRect (rebar_window, &rect) ;
    toolheight = rect.bottom ;
  }
  CalculateClientWindows (true) ;
  PovInvalidateRect (main_window, NULL, true) ;
}

/*
 * Return true if we are to return 0 to Windows, false if we are to continue.
 */
bool handle_main_command (WPARAM wParam, LPARAM lParam)
{
  int         n ;
  char        *s ;
  RECT        rect ;
  static char str [8192] ;
  vfeWinSession& Session(GetSession());

  if (process_toggles (wParam))
    return (true) ;

  if (LOWORD (wParam) >= CM_FIRSTTOOL && LOWORD (wParam) <= CM_LASTTOOL)
  {
    std::string tool = parse_tool_command (tool_commands [LOWORD (wParam) - CM_FIRSTTOOL]) ;
    if (GetHKCU("General", "Debug", 0))
      message_printf ("Tool request - in '%s', out '%s'\n", tool_commands [LOWORD (wParam) - CM_FIRSTTOOL], tool.c_str ()) ;
    else
      execute_tool (&tool [0]) ;                // (CreateProcess wants a text that it may write into)
    return (true) ;
  }

  if (LOWORD (wParam) >= CM_FIRSTMENUHELP && LOWORD (wParam) <= CM_LASTMENUHELP)
  {
    menuhelp (LOWORD (wParam)) ;
    return (true) ;
  }

#ifdef RTR_SUPPORT
  if (LOWORD (wParam) >= CM_FIRSTVIDEOSOURCE && LOWORD (wParam) <= CM_LASTVIDEOSOURCE)
  {
    const char *name = get_video_source_menu_name (LOWORD (wParam)) ;
    if (name != NULL)
    {
      CheckMenuRadioItem (hVidcapMenu, CM_FIRSTVIDEOSOURCE, CM_LASTVIDEOSOURCE, LOWORD (wParam), MF_BYCOMMAND) ;
      status_printf (StatusMessage, "Selected video source '%s'", name) ;
      SetVideoSourceName (name) ;
      PutHKCU ("RTR", "VideoSource", name) ;
    }
    return (true) ;
  }

  if (LOWORD (wParam) == CM_ALLOWVIDEOCAPTURE)
  {
    bool allowed = !GetVideoCaptureAllowed () ;
    SetVideoCaptureAllowed (allowed) ;
    CheckMenuItem (hVidcapMenu, CM_ALLOWVIDEOCAPTURE, MF_BYCOMMAND | (allowed ? MF_CHECKED : MF_UNCHECKED)) ;
    PutHKCU ("RTR", "AllowVideoCapture", allowed ? 1U : 0U) ;
    status_printf (StatusMessage, allowed ? "Scenes may now use video capture" : "Video capture is switched off") ;
    return (true) ;
  }
#endif

  if (LOWORD (wParam) >= CM_FIRSTEDITNOTIFY && LOWORD (wParam) <= CM_LASTEDITNOTIFY)
  {
    switch (LOWORD (wParam) - CM_FIRSTEDITNOTIFY)
    {
      case NotifyTabChange :
           if ((lParam & EDIT_MSG_SELECTED) == 0)
           {
             build_editor_menu (hMainMenu) ;
             PVEnableMenuItem (CM_FILESAVE, (lParam & EDIT_CURRENT_MODIFIED) ? MF_ENABLED : MF_GRAYED) ;
             PVEnableMenuItem (CM_FILECLOSE, MF_ENABLED) ;
             s = EditGetFilename(true) ;
             if (s != NULL && *s != '\0')
             {
               sprintf (str, rendersleep ? "POV-Ray (paused) - %s" : "POV-Ray - %s", s) ;
               SetCaption (str) ;
             }
             else
               SetCaption (rendersleep ? "POV-Ray for Windows (paused)" : "POV-Ray for Windows") ;
           }
           else
           {
             build_main_menu (hMainMenu) ;
             PVEnableMenuItem (CM_FILESAVE, MF_GRAYED) ;
             PVEnableMenuItem (CM_FILECLOSE, MF_GRAYED) ;
             SetCaption (rendersleep ? "POV-Ray for Windows (paused)" : "POV-Ray for Windows") ;
           }
           // the render shown under the text: the file now shown is measured for a picture beside it
           UnderlayTabChanged () ;
           break ;

      case NotifyModifiedChange :
           PVEnableMenuItem (CM_FILESAVE, lParam ? MF_ENABLED : MF_GRAYED) ;
           s = EditGetFilename(true) ;
           if (s != NULL && *s != '\0')
           {
             sprintf (str, rendersleep ? "POV-Ray (paused) - %s" : "POV-Ray - %s", s) ;
             SetCaption (str) ;
           }
           else
             SetCaption (rendersleep ? "POV-Ray for Windows (paused)" : "POV-Ray for Windows") ;
           break ;

      case NotifyFocusSaveModified :
           FeatureNotify ("FocusSaveModified",
                          "POV-Ray - Modified Files Auto-Saved",
                          "Your modified files were automatically saved when you switched to another "
                          "application. This is necessary for the Auto-Reload feature to work. If you "
                          "do not want this to happen, turn auto-reload off via the Editor menu.\n\n"
                          "Click Help for more information.",
                          "auto-reload", false) ;
           break ;

      case NotifyExitRequest :
           handle_main_command (CM_FILEEXIT, 0) ;
           break ;

      case NotifyKeysChanged :
           set_menu_keys () ;
           break ;

      case NotifyEditorMessage :
           // a notice from the editor (problems in its settings files, a file it could not write)
           if (lParam != 0)
           {
             buffer_message (mIDE, (const char *) lParam) ;
             buffer_message (mIDE, "\n") ;
           }
           break ;
    }
    return (true) ;
  }

  switch (LOWORD (wParam))
  {
    case CM_HIDENEWUSERHELP :
         set_newuser_menus (hide_newuser_help) ;
         return (0) ;

    case CM_IO_NO_RESTRICTIONS :
    case CM_IO_RESTRICT_WRITE :
    case CM_IO_RESTRICT_READWRITE :
         io_restrictions = LOWORD (wParam) - CM_IO_NO_RESTRICTIONS ;
         PVCheckMenuRadioItem (CM_IO_NO_RESTRICTIONS, CM_IO_RESTRICT_READWRITE, LOWORD (wParam)) ;
         PutHKCU ("Scripting", "IO Restrictions", io_restrictions) ;
         SetupFrontend();
         return (0) ;

    case CM_SHOWMAINWINDOW :
         if (main_window_hidden)
         {
           if (ListenMode)
           {
             char *s = "POV-Ray is in network listen mode. Press OK to continue listening or "
                       "CANCEL to shut down and exit." ;
             if (MessageBox (main_window, s, "POV-Ray - Network Listen Mode", MB_OKCANCEL) == IDOK)
               return (0) ;
             TaskBarDeleteIcon (main_window, 0) ;
             DestroyWindow (main_window) ;
             return (0) ;
           }
           ShowWindow (main_window, SW_SHOW) ;
           ShowWindow (main_window, SW_RESTORE) ;
           if (RenderwinIsChild == false && HideRenderWithMain == true)
             if (GetRenderWindow() != NULL)
               GetRenderWindow()->Show();
           PVModifyMenu (CM_SHOWMAINWINDOW, MF_STRING, CM_SHOWMAINWINDOW, menu_text_with_key ("Minimize to System &Tray", "SystemTray").c_str ()) ;
           main_window_hidden = 0 ;
           TaskBarDeleteIcon (main_window, 0) ;
         }
         else
         {
           if (use_taskbar)
           {
             char *s = "POV-Ray (Restore: DblClk ; Menu: Mouse Btn 2)" ;
             if (ListenMode)
               s = "POV-Ray: Network Listen Mode - DblClick for Options" ;
             if (TaskBarAddIcon (main_window, 0, ourIcon, s))
             {
               ShowWindow (main_window, SW_MINIMIZE) ;
               ShowWindow (main_window, SW_HIDE) ;
               if (RenderwinIsChild == false && HideRenderWithMain == true)
                 if (GetRenderWindow() != NULL)
                   GetRenderWindow()->Hide();
               PVModifyMenu (CM_SHOWMAINWINDOW, MF_STRING, CM_SHOWMAINWINDOW, menu_text_with_key ("Restore &Main Window from System Tray", "SystemTray").c_str ()) ;
               main_window_hidden = true ;
             }
           }
         }
         return (0) ;

    case CM_FILENEW :
         EditOpenFile (NULL) ;
         return (0) ;

    case CM_FILEOPEN :
         EditBrowseFile (true) ;
         return (0) ;

    case CM_FILESAVE :
         EditSaveFile (NULL) ;
         return (0) ;

    case CM_FILECLOSE :
         EditCloseFile (NULL) ;
         return (0) ;

    case CM_RENDERSLEEP :
         if (Session.BackendFailed())
           break ;
         if (!Session.IsPausable())
           break ;
         if (Session.Paused())
         {
           if (Session.Resume())
           {
             SetCaption ("POV-Ray for Windows") ;
             FlashWindow (main_window, 0) ;
             SleepTimeEnd = clock () ;
             SleepTimeTotal += SleepTimeEnd - SleepTimeStart ;
             say_status_message (StatusPPS, "") ;
             rendersleep = false ;
             SendMessage (toolbar_window, TB_CHECKBUTTON, (WPARAM) CM_RENDERSLEEP, 0) ;
           }
           else
             SendMessage (toolbar_window, TB_CHECKBUTTON, (WPARAM) CM_RENDERSLEEP, MAKELONG (1, 0)) ;
         }
         else
           if (Session.Pause () == false)
             SendMessage (toolbar_window, TB_CHECKBUTTON, (WPARAM) CM_RENDERSLEEP, 0) ;
         break ;

    case CM_DROPEDITOR :
    case CM_DROPRENDERER :
    case CM_DROPQUEUE :
         drop_choice = LOWORD (wParam) == CM_DROPRENDERER ? dcRenderAtOnce : LOWORD (wParam) == CM_DROPQUEUE ? dcIntoQueue : dcOpenInEditor ;
         PutHKCU ("General", "DropToEditor", drop_choice) ;
         drop_menus () ;
         break ;

    case CM_RENDERPLACEFIRST :
    case CM_RENDERPLACEEVERY :
    case CM_RENDERPLACELAST :
         RenderwinPlacement = LOWORD (wParam) - CM_RENDERPLACEFIRST ;
         PutHKCU ("RenderWindow", "Placement", RenderwinPlacement) ;
         PVCheckMenuRadioItem (CM_RENDERPLACEFIRST, CM_RENDERPLACELAST, LOWORD (wParam)) ;
         for (int id = CM_RENDERSIDEAUTO ; id <= CM_RENDERFOLLOWNEVER ; id++)
           PVEnableMenuItem (id, RenderwinPlacement == rpWhereLeft ? MF_GRAYED : MF_ENABLED) ;
         break ;

    case CM_RENDERSIDEAUTO :
    case CM_RENDERSIDELEFT :
    case CM_RENDERSIDERIGHT :
         RenderwinSide = LOWORD (wParam) - CM_RENDERSIDEAUTO ;
         PutHKCU ("RenderWindow", "PlacementSide", RenderwinSide) ;
         PVCheckMenuRadioItem (CM_RENDERSIDEAUTO, CM_RENDERSIDERIGHT, LOWORD (wParam)) ;
         break ;

    case CM_RENDERDRAGSELECTS :
         RenderwinDragSelects = !RenderwinDragSelects ;
         PutHKCU ("RenderWindow", "DragSelects", RenderwinDragSelects) ;
         PVCheckMenuItem (CM_RENDERDRAGSELECTS, RenderwinDragSelects ? MF_CHECKED : MF_UNCHECKED) ;
         break ;

    case CM_RENDERFOLLOWMOVING :
    case CM_RENDERFOLLOWAFTER :
    case CM_RENDERFOLLOWNEVER :
         RenderwinFollow = LOWORD (wParam) - CM_RENDERFOLLOWMOVING ;
         PutHKCU ("RenderWindow", "Follow", RenderwinFollow) ;
         PVCheckMenuRadioItem (CM_RENDERFOLLOWMOVING, CM_RENDERFOLLOWNEVER, LOWORD (wParam)) ;
         break ;

    case CM_RENDERPLACEOFFSET :
         DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_RENDEROFFSET), main_window, (DLGPROC) PovRenderOffsetDialogProc, (LPARAM) main_window) ;
         break ;

    case CM_UNDERLAYOFF :
    case CM_UNDERLAYEDITOR :
    case CM_UNDERLAYMESSAGES :
    case CM_UNDERLAYBOTH :
    case CM_UNDERLAYHIDEWINDOW :
    case CM_UNDERLAYSETTINGS :
         // Options > Render Window > Render Underlay (pvunderlaydlg.cpp)
         UnderlayCommand (LOWORD (wParam)) ;
         return (true) ;

    case CM_OPENPICTURE :
    case CM_PICTUREBRIGHTER :
    case CM_PICTUREDARKER :
    case CM_PICTUREEXPOSURE0 :
    case CM_PICTUREZOOMIN :
    case CM_PICTUREZOOMOUT :
    case CM_PICTUREACTUALSIZE :
    case CM_PICTUREFIT :
         // Render > Open Picture, and the right-click menus of the render window (pvpicturewin.cpp)
         PictureCommand (LOWORD (wParam)) ;
         return (true) ;

    case CM_RENDERPEEK :
         // Render > Peek at Render; from its key (an accelerator: the high word 1) it shows while the key is held
         UnderlayPeekCommand (HIWORD (wParam) == 1) ;
         return (true) ;

    case CM_RENDERHDRAUTO :
    case CM_RENDERHDROFF :
         RenderwinHdr = LOWORD (wParam) == CM_RENDERHDRAUTO ? HdrAutomatic : HdrOff ;
         PutHKCU ("RenderWindow", "HDRDisplay", RenderwinHdr) ;
         hdr_apply () ;
         break ;

    case CM_RENDERHDRMAX :
    case CM_RENDERHDR8 :
    case CM_RENDERHDR4 :
    case CM_RENDERHDR2 :
         RenderwinHdrLimit = LOWORD (wParam) == CM_RENDERHDR8 ? 8 : LOWORD (wParam) == CM_RENDERHDR4 ? 4 :
                             LOWORD (wParam) == CM_RENDERHDR2 ? 2 : 0 ;
         PutHKCU ("RenderWindow", "HDRHighlights", RenderwinHdrLimit) ;
         hdr_apply () ;
         break ;

    case CM_RENDERPRIORITY_BACKGROUND :
    case CM_RENDERPRIORITY_LOW :
    case CM_RENDERPRIORITY_NORMAL :
    case CM_RENDERPRIORITY_HIGH :
         render_priority = LOWORD (wParam) ;
         PVCheckMenuRadioItem (CM_RENDERPRIORITY_BACKGROUND, CM_RENDERPRIORITY_HIGH, render_priority) ;
         PutHKCU ("Renderer", "Priority", render_priority) ;
         // only change process priority when the renderer is running
         if (rendering)
           set_render_priority (render_priority) ;
         return (true) ;

    case CM_COMPLETION_EXIT :
    case CM_COMPLETION_NOTHING :
    case CM_COMPLETION_MESSAGE :
         PVCheckMenuItem (on_completion, MF_UNCHECKED) ;
         on_completion = LOWORD (wParam) ;
         PVCheckMenuItem (on_completion, MF_CHECKED) ;
         PutHKCU ("Renderer", "Completion", on_completion) ;
         return (true) ;

    case CM_PREVWINDOW :
         EditNextTab (false) ;
         return (true) ;

    case CM_NEXTWINDOW :
         EditNextTab (true) ;
         return (true) ;

    case CM_USETOOLBAR :
         if (rebar_window == NULL)
           return (true) ;
         ShowWindow (rebar_window, use_toolbar ? SW_SHOW : SW_HIDE) ;
         // this seems to be needed to get the rebar to redraw properly with v4.72 of comctrl32.dll.
         InvalidateRect (main_window, NULL, true) ;
         toolheight = 0 ;
         GetClientRect (main_window, &rect) ;
         SendMessage (main_window, WM_SIZE, SIZE_RESTORED, MAKELPARAM (rect.right, rect.bottom)) ;
         return (true) ;

    case CM_SINGLEINSTANCE :
         PutHKCU ("General", "OneInstance", one_instance) ;
         return (true) ;

    case CM_FILEEXIT :
         if (rendering)
         {
           if (MessageBox (main_window,
                           "POV-Ray is currently rendering - do you want to stop ?",
                           "Stop rendering ?",
                           MB_ICONQUESTION | MB_YESNO) == IDYES)
           {
             if (!EditCanClose (true))
               return (true) ;
             if (!quit)
               quit = time (NULL) ;
             cancel_render () ;
           }
         }
         else
         {
           if (!EditCanClose (true))
             return (true) ;
           DestroyWindow (main_window) ;
         }
         return (true) ;

    case CM_STARTRENDER :
         // Start rendering (the key map's StartRendering, F5) never stops a render: Shift+F5 does, or Alt+G
         if (rendering)
           return (true) ;
    case CM_FILERENDER :
    case CM_STOPRENDER :
         if (Session.BackendFailed())
           return (true) ;
         // Stop rendering (the toolbar's Stop button, the key map's StopRendering) never starts a render
         if (!rendering && LOWORD (wParam) == CM_STOPRENDER)
           return (true) ;
         if (!rendering)
         {
           if (EditSaveModified (NULL) == 0)
             return (true) ;
           if ((EditGetFlags () & EDIT_MSG_SELECTED) == 0)
           {
             if ((s = EditGetFilename(false)) == NULL || IsBuiltinFilePath (ASCIItoUCS2String (s)))
             {
               PovMessageBox ("No file to render in current editor tab!", "Cannot render") ;
               return (true) ;
             }
             n = get_file_type (s) ;
             if (n == filePOV || n == fileINI || !ExternalDragFunction (s, dfRenderEditor))
               PostMessage (main_window, EDITOR_RENDER_MESSAGE, 0, (LPARAM) s) ;
             return (true) ;
           }
           SetForegroundWindow (main_window) ;
           if (!ExternalDragFunction (source_file_name, dfRenderMessage))
             start_rendering (false) ;
         }
         else
         {
           if (Session.GetBackendState () >= kStopping)
             return (true) ;
           if (OkToStopRendering ())
           {
             if (rendersleep)
             {
               SleepTimeEnd = clock () ;
               SleepTimeTotal += SleepTimeEnd - SleepTimeStart ;
               rendersleep = false ;
             }
             stop_rendering = true ;
             cancel_render () ;
           }
         }
         return (true) ;

    case CM_DUMPPANE :
         dump_pane_to_clipboard () ;
         return (true) ;

    // the message pane's own Edit menu (on the Messages tab) and its context menu
    case CM_PANECOPY :
         MessagePaneCopy (false) ;
         return (true) ;

    case CM_PANESELECTALL :
         MessagePaneSelectAll () ;
         return (true) ;

    case CM_PANEFIND :
         EditMessagePaneFind () ;
         return (true) ;

    case CM_PANEFINDNEXT :
    case CM_PANEFINDPREVIOUS :
         EditMessagePaneFindNext (LOWORD (wParam) == CM_PANEFINDPREVIOUS) ;
         return (true) ;

    case CM_PANEFOLDALL :
    case CM_PANEUNFOLDALL :
         MessagePaneFoldAll (LOWORD (wParam) == CM_PANEUNFOLDALL) ;
         return (true) ;

    case CM_MESSAGEOPTIONS :
         EditShowMessageOptions () ;
         return (true) ;

    case CM_PREFERENCES :
         EditShowPreferences () ;
         return (true) ;

    case CM_CLEARMESSAGES :
         clear_messages () ;
         return (true) ;

    case CM_FORCE8BITS :
         detect_graphics_config () ;
         if (hPalApp)
           DeleteObject (hPalApp) ;
         hPalApp = WinLegacyDisplay::CreatePalette (NULL, 0, render_bitmap_depth != 24) ;
         buffer_message (mIDE, render_bitmap_depth == 24 ? "Using 24-bit internal bitmap\n" :
                                                           renderwin_8bits ? "Using 8-bit dithered internal bitmap (menu setting)\n" :
                                                                             "Using 8-bit dithered internal bitmap (4 or 8-bit video mode)\n") ;
         return (true) ;

    case CM_RENDERABOVEMAIN :
         // TODO FIXME CJC
#if 0
         // simply re-parenting doesn't seem to have the desired effect. sigh.
         WinDisplay *rw = GetRenderWindow();
         if (rw != NULL)
         {
           oldHwnd = render_window ;
           render_window = NULL ;
           ShowWindow (oldHwnd, SW_HIDE) ;
           SetForegroundWindow (main_window) ;
           DestroyWindow (oldHwnd) ;
           renderwin_manually_closed = false ;
           create_render_window (true) ;
           ShowWindow (render_window, SW_SHOW) ;
         }
#endif
         PVEnableMenuItem (CM_RENDERHIDE, RenderwinIsChild ? MF_GRAYED : MF_ENABLED) ;
         PVEnableMenuItem (CM_RENDERACTIVE, RenderwinIsChild ? MF_GRAYED : MF_ENABLED) ;
         return (true) ;

    case CM_HELPABOUT :
         ShowAboutBox () ;
         return (true) ;

    case CM_TOOLBARCMDLINE :
         if (!rendering)
         {
           SetFocus (toolbar_cmdline) ;
           SendMessage (toolbar_cmdline, EM_SETSEL, 0, -1) ;
         }
         return (true) ;

    case CM_RENDERINSERT :
         if (!rendering)
           RenderInsertMenu () ;
         return (true) ;

    case CM_COMMANDLINE :
         if (!rendering && PictureSettings (main_window, psLast))
         {
           if (!ExternalDragFunction (source_file_name, dfRenderCommandLine))
             start_rendering (false) ;
         }
         return (true) ;

    case CM_RENDERSHOW :
         if (GetRenderWindow() != NULL)
         {
           GetRenderWindow()->Show();
           PVEnableMenuItem (CM_RENDERSHOW, MF_GRAYED) ;
           PVEnableMenuItem (CM_RENDERCLOSE, MF_ENABLED) ;
         }
         return (true) ;

    case CM_RENDERCLOSE :
         if (GetRenderWindow() != NULL)
         {
           if (GetForegroundWindow () == GetRenderwinHandle())
             if (RenderwinIsChild)
               SetForegroundWindow (main_window) ;
           GetRenderWindow()->Hide();
           PVEnableMenuItem (CM_RENDERSHOW, MF_ENABLED) ;
           PVEnableMenuItem (CM_RENDERCLOSE, MF_GRAYED) ;
         }
         return (true) ;

    case CM_RENDERDESTROY :
         if (GetForegroundWindow () == (HWND) lParam)
           SetForegroundWindow (main_window) ;
         DestroyWindow ((HWND) lParam) ;
         return (true) ;

    case CM_CLEARQUEUE :
         TheFileQueue.Clear () ;
         update_queue_status (true) ;
         return (true) ;

    case CM_FILEQUEUE :
         ShowFileQueue () ;
         return (true) ;

    case CM_AUTORENDER :
         FileQueueChanged () ;
         return (true) ;

    case CM_SOURCEFILE :
         if (!rendering)
         {
           if ((s = file_open (main_window)) != NULL)
           {
             strcpy (source_file_name, s) ;
             splitpath (source_file_name, lastRenderPath, lastRenderName) ;
             validatePath (lastRenderPath) ;
             if (!ExternalDragFunction (source_file_name, dfRenderSourceFile))
               start_rendering (false) ;
           }
         }
         return (true) ;

    case CM_RENDERSOUNDS :
         hh_aklink.pszKeywords = "sounds" ;
         DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_SOUNDS), main_window, (DLGPROC) PovSoundsDialogProc, (LPARAM) main_window) ;
         return (true) ;

    case CM_RENDERTHREADCOUNT :
         hh_aklink.pszKeywords = "thread count" ; // TODO
         DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_THREADS), main_window, (DLGPROC) PovThreadCountDialogProc, (LPARAM) main_window) ;
         return (true) ;

    case CM_DEMO :
         if (!rendering && !running_demo)
         {
           if (save_demo_file (demo_file_name, demo_ini_name) != NULL)
           {
             if (!demo_mode)
             {
               if (DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_SHORTCOMMANDLINE), main_window, (DLGPROC) PovShortCommandLineDialogProc, (LPARAM) main_window))
               {
                 running_demo = true ;
                 if (!restore_command_line)
                   strcpy (old_command_line, command_line) ;
                 restore_command_line = true ;
                 sprintf (command_line, "Include_Ini=\"%s\" Input_File_Name=\"%s\" ", demo_ini_name, demo_file_name) ;
                 strcat (command_line, old_command_line) ;
                 ignore_auto_ini = true ;
                 start_rendering (true) ;
               }
             }
             else
             {
               if (!restore_command_line)
                 strcpy (old_command_line, command_line) ;
               restore_command_line = true ;
               sprintf (command_line, "Include_Ini=\"%s\" Input_File_Name=\"%s\" ", demo_ini_name, demo_file_name) ;
               running_demo = true ;
               start_rendering (true) ;
             }
           }
         }
         return (true) ;

    case CM_BENCHMARK :
    case CM_BENCHMARKONETHREAD :
         if (rendering)
           return (0) ;
         n = Get_Benchmark_Version () ;
         if (!benchmark_mode)
         {
           hh_aklink.pszKeywords = "Run Benchmark" ;
           sprintf (str, "This command will run the standard POV-Ray benchmark version %x.%02x.\n", n / 256, n % 256) ;
           strcat (str, "This will take some time, and there will be no display or file output.\n\n") ;
           strcat (str, "Note that the benchmark has changed since v3.6 and cannot be compared with it.\n\n") ;
           if (LOWORD (wParam) == CM_BENCHMARK)
           {
             sprintf(str + strlen(str), "The benchmark will be rendered using %d threads. Continue?", ThreadCount) ;
             benchmark_multithread = true ;
           }
           else
           {
             strcat (str, "The benchmark will be rendered using a single thread. Continue?") ;
             benchmark_multithread = false ;
           }
           if (MessageBox (main_window, str, "Standard Benchmark", MB_YESNO | MB_ICONINFORMATION | MB_HELP) != IDYES)
             return (0) ;
         }
         GetTempPath (_MAX_PATH - 16, demo_file_name) ;
         appendPathSeparator(demo_file_name) ;
         strcpy (demo_ini_name, demo_file_name) ;
         strcat (demo_file_name, "POVBENCH.$$1") ;
         strcat (demo_ini_name, "POVBENCH.$$2") ;
         if (Write_Benchmark_File (demo_file_name, demo_ini_name))
         {
           running_benchmark = running_demo = true ;
           int threadCount = benchmark_threads () ;
           message_printf ("Running standard POV-Ray benchmark version %x.%02x using %d thread%s\n", n / 256, n % 256, threadCount, threadCount > 1 ? "s" : "") ;
           buffer_message (mDivider, "\n") ;
           status_printf (0, "Running standard POV-Ray benchmark version %x.%02x\n", n / 256, n % 256) ;
           start_rendering (true) ;
         }
         else
           PovMessageBox ("Failed to write temporary files", "Benchmark Failed") ;
         return (true) ;

    case CM_LOADTOOLMENU :
         ExternalEvent (EventLoadToolMenu, 0) ;
         load_tool_menu (ToolIniFileName) ;
         break ;

    case CM_HELPLOOKUP :
         if (GetFocus () == GetRenderwinHandle ())
         {
           hh_aklink.pszKeywords = "Render Window" ;
           HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
           return (true) ;
         }
         if (GetFocus () == toolbar_cmdline)
         {
           hh_aklink.pszKeywords = "Toolbar Command Line" ;
           HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
           return (true) ;
         }
         if (GetFocus () == toolbar_combobox)
         {
           hh_aklink.pszKeywords = "Preset Rendering Options" ;
           HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
           return (true) ;
         }
         if ((EditGetFlags () & EDIT_MSG_SELECTED) != 0)
           HtmlHelp (NULL, engineHelpPath, HH_DISPLAY_TOC, 0) ;
         else
           EditContextHelp () ;
         return (true) ;

    case CM_HELPPOVWIN :
         hh_aklink.pszKeywords = "welcome" ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         return (true) ;

    case CM_HELPSCENE :
         hh_aklink.pszKeywords = "Scene Description Language" ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         return (true) ;

    case CM_GOPOVRAYORG :
         ShellExecute (NULL, NULL, "http://www.povray.org/", NULL, NULL, SW_SHOWNORMAL) ;
         return (true) ;

    case CM_HELPBUGS :
         hh_aklink.pszKeywords = "Bug Reports" ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         return (true) ;

    case CM_HELPCHANGES :
         EditShowBuiltinFile (CHANGESFILE) ;
         return (true) ;

    case CM_POVLEGAL :
         ShowLicense (main_window) ;
         return (true) ;

    case CM_CHECKUPDATENOW:
#if POV_RAY_HAS_UPDATE_CHECK
         ManualUpdateCheck();
#endif
         return true;
   }
   return (false) ;
}

LRESULT CALLBACK PovMainWndProc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   i ;
  char                  *s ;
  char                  str [4096] ;
  bool                  f ;
  HDC                   hdc ;
  RECT                  rect ;
  POINT                 pt ;
  NMHDR                 *nmh ;
  DWORD                 result = 0 ;
  HPALETTE              oldPalette ;
  TOOLTIPTEXT           *t  ;
  COPYDATASTRUCT        *cd ;
  vfeSession&           Session (GetSession());

  PROCESS_MEMORY_COUNTERS memInfo;

  // a monitor plugged in or out, a new display mode (perhaps HDR switched on or off): the render window's HDR looks at
  // the monitors at once (before the theme, which may take the settings message)
  if (message == WM_DISPLAYCHANGE || message == WM_SETTINGCHANGE)
    WinLegacyDisplay::DisplayChanged () ;
  // high contrast switched on or off: the render under the text of a pane is not shown with it
  if (message == WM_SETTINGCHANGE || message == WM_SYSCOLORCHANGE)
  {
    UnderlaySystemChanged () ;
    UnderlayMenus () ;
  }

  switch (message)
  {
    case WM_DPICHANGED :
         // Per Monitor v2: new DPI in HIWORD (wParam), the suggested window rectangle in lParam
         OnMainDpiChanged (HIWORD (wParam), (const RECT *) lParam) ;
         return (0) ;

    case WM_SETTINGCHANGE :
    case WM_SYSCOLORCHANGE :
         // Scintilla needs these from its container (ScintillaDoc.html, "Notifications")
         EditForwardMessage (message, wParam, lParam) ;
         MessagePaneForward (message, wParam, lParam) ;
         break ;

    case WM_COPYDATA :
         cd = (COPYDATASTRUCT *) lParam ;
         // the data must hold a terminated string
         if (cd == NULL || cd->lpData == NULL || cd->cbData == 0 || memchr (cd->lpData, '\0', cd->cbData) == NULL)
           return (0) ;
         if (cd->dwData == EDIT_FILE)
         {
           if (strlen ((char *) cd->lpData) >= _MAX_PATH)
           {
             PovMessageBox ("The file name passed by another instance of POV-Ray is too long", "Edit File") ;
             return (0) ;
           }
           strncpy (str, (char *) cd->lpData, sizeof (str) - 1) ;
           str [sizeof (str) - 1] = '\0' ;
           if (EditGetFlags () & EDIT_CAN_OPEN)
             EditOpenFile (str) ;
           return (0) ;
         }
         if (cd->dwData == RENDER_FILE)
         {
           if (strlen ((char *) cd->lpData) >= _MAX_PATH)
           {
             PovMessageBox ("The file name passed by another instance of POV-Ray is too long", "Render File") ;
             return (0) ;
           }
           strncpy (str, (char *) cd->lpData, sizeof (str) - 1) ;
           str [sizeof (str) - 1] = '\0' ;
           if (rendering)
             return (0) ;
           strcpy (source_file_name, str) ;
           start_rendering (false) ;
           return (0) ;
         }
         return (1) ;

    case COPY_COMMANDLINE_MESSAGE :
         command_line [sizeof (command_line) - 1] = '\0' ;
         strncpy (command_line, (LPCSTR) lParam, sizeof (command_line) - 1) ;
         SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
         SendMessage (toolbar_cmdline, EM_SETSEL, 0, strlen (command_line)) ;
         SetFocus (toolbar_cmdline) ;
         return (true) ;

    case WM_HELP :
         // we expect that whatever routine caused the WM_HELP would have set up the keyword
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         return (true) ;

    case KEYWORD_LOOKUP_MESSAGE :
         hh_aklink.pszKeywords = (LPCSTR) lParam ;
         if (strncmp (hh_aklink.pszKeywords, "oooo", 4) == 0)
           hh_aklink.pszKeywords = ""  ;
         if (strncmp (hh_aklink.pszKeywords, "//", 2) == 0)
           hh_aklink.pszKeywords = ""  ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         return (true) ;

    case TASKBAR_NOTIFY_MESSAGE :
         if (lParam == WM_LBUTTONDBLCLK)
         {
           if (ListenMode)
           {
             char *s = "POV-Ray is in network listen mode. Press OK to continue listening or "
                       "CANCEL to shut down and exit." ;
             if (MessageBox (main_window, s, "POV-Ray - Network Listen Mode", MB_OKCANCEL | MB_SYSTEMMODAL) == IDOK)
               return (0) ;
             TaskBarDeleteIcon (main_window, 0) ;
             DestroyWindow (main_window) ;
             return (0) ;
           }
           ShowWindow (main_window, SW_SHOW) ;
           ShowWindow (main_window, SW_RESTORE) ;
           if (RenderwinIsChild == false && HideRenderWithMain == true)
             if (GetRenderWindow() != NULL)
               GetRenderWindow()->Show();
           PVModifyMenu (CM_SHOWMAINWINDOW, MF_STRING, CM_SHOWMAINWINDOW, menu_text_with_key ("Minimize to System &Tray", "SystemTray").c_str ()) ;
           main_window_hidden = 0 ;
           TaskBarDeleteIcon (main_window, 0) ;
           return (0) ;
         }
         if (lParam == WM_RBUTTONDOWN)
         {
           if (ListenMode)
             return (0) ;
           if (hPopupMenus != NULL)
           {
             GetCursorPos (&pt) ;
             SetForegroundWindow (main_window) ;
             TrackPopupMenu (GetSubMenu (hPopupMenus, 0), TPM_LEFTALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, main_window, NULL) ;
             return (0) ;
           }
         }
         return (0) ;

    case WM_ENTERSIZEMOVE :
         MainSizeMove = true ;
         if (!IsW95UserInterface)
           break ;
         resizing = true ;
         break ;

    case WM_EXITSIZEMOVE :
         // the move or size has ended: an attached render window comes back beside the main window
         MainSizeMove = false ;
         FollowMainWindow (GetRenderwinHandle (), true) ;
         if (!IsW95UserInterface)
           break ;
         resizing = false ;
         InvalidateRect (message_window, NULL, true) ;
         break ;

    case WM_SETFOCUS :
         // After a dialog has been displayed, Windows will give the focus
         // back to our main window. We need to farm the focus off to whatever
         // window should have it. EditSetFocus () will handle this for us.
         EditSetFocus () ;
         return (0) ;

    case EDITOR_RENDER_MESSAGE :
         if (rendering)
         {
           if (OkToStopRendering ())
           {
             stop_rendering = true ;
             cancel_render () ;
           }
           return (0) ;
         }
         strcpy (source_file_name, (char *) lParam) ;
         if (is_non_primary_file(source_file_name))
         {
           char fn[_MAX_PATH + 1];

           strcpy(fn, source_file_name);
           _strlwr(fn);

           // see if we have a previous decision recorded for this file.
           map<string, bool>::const_iterator altit = IncludeAlternateDecisionMap.find(fn);
           if (altit == IncludeAlternateDecisionMap.end() || altit->second == true)
           {
             // either there is no decision recorded, or the decision was 'yes'
             // in either case we need to find the alternate filename
             map<string, string>::const_iterator it = IncludeToSourceMap.find(fn);
             if (it != IncludeToSourceMap.end())
             {
               // we've found the alternate filename. do we need to ask the user about it?
               if (altit == IncludeAlternateDecisionMap.end())
               {
                 // yes we do.
                 switch (DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_RENDERALTERNATEFILE), main_window, (DLGPROC) RenderAlternativeFileDialogProc, (LPARAM) it->second.c_str()))
                 {
                   case IDYES:
                     // record the decision
                     IncludeAlternateDecisionMap.insert(pair<string, bool>(fn, true));
                     strcpy(source_file_name, it->second.c_str());
                     break;

                   case IDOK:
                     // we don't record this decision
                     strcpy(source_file_name, it->second.c_str());
                     break;

                   case IDNO:
                     // record the decision
                     IncludeAlternateDecisionMap.insert(pair<string, bool>(fn, false));
                     break;

                   case IDCANCEL:
                   default:                         // no answer: the program ends
                     return (0) ;
                 }
               }
               else
                 strcpy(source_file_name, it->second.c_str());
             }
           }
         }
         splitpath (source_file_name, lastRenderPath, lastRenderName) ;
         if (!ExternalDragFunction (source_file_name, dfRenderEditor))
           start_rendering (false) ;
         return (0) ;

    case CREATE_RENDERWIN_MESSAGE :
         // wParam 1: a render window that is there already goes beside the main window
         if (wParam == 1)
         {
           PlaceRenderWindow (reinterpret_cast<HWND> (lParam)) ;
           return (0) ;
         }
         if (dynamic_cast<WinDisplay *>(reinterpret_cast<WinDisplay *>(lParam)) != NULL)
           return (dynamic_cast<WinDisplay *>(reinterpret_cast<WinDisplay *>(lParam))->CreateRenderWindow());
         return (0) ;

    case GUIEXT_CREATE_EDITOR :
         if (wParam == 0)
         {
           message_printf ("External application or GUIEXT sent zero-length wParam for GUIEXT_CREATE_EDITOR\n") ;
           return (0) ;
         }
         if (IsBadReadPtr ((void *) lParam, wParam + 1))
         {
           message_printf ("External application or GUIEXT sent bad paramstr address for GUIEXT_CREATE_EDITOR\n") ;
           return (0) ;
         }
         if (((char *) lParam) [wParam] != '\0')
         {
           message_printf ("External application or GUIEXT sent non-NULL terminated paramstr for GUIEXT_CREATE_EDITOR\n") ;
           return (0) ;
         }
         return (EditExternalOpenFile ((char *) lParam)) ;

    case WM_NOTIFY :
         nmh = (NMHDR *) lParam ;
         if (nmh->hwndFrom == tab_window)
         {
           EditPassOnMessage (hwnd, message, wParam, lParam, &result) ;
           break ;
         }
         if (nmh->hwndFrom == rebar_window)
         {
           switch (nmh->code)
           {
             case RBN_HEIGHTCHANGE :
                  if (!use_toolbar)
                    break ;
                  GetClientRect (rebar_window, &rect) ;

                  // under XP with comctrl v6 it has been noticed that this event will occur
                  // when the main window is minimized, before the parent's WM_SIZE message
                  // is received, and that the return value from GetClientRect () seems to
                  // be rather strange (e.g. 0,0,202,0 where the actual height is about 75.)
                  if (rect.right == rect.left)
                    break ;

                  toolheight = rect.bottom ;
                  CalculateClientWindows (true) ;
                  break ;
           }
           break ;
         }
         if (nmh->hwndFrom == StatusTooltip)
         {
           if (HandleStatusTooltip(nmh))
             return 0;
           break;
         }
         switch (nmh->code)
         {
           case TTN_NEEDTEXT :
                t = (TOOLTIPTEXT *) lParam ;
                if (use_tooltips == 0)
                {
                  t->lpszText = NULL ;
                  t->hinst = 0 ;
                  break ;
                }
                t->hinst = hInstance ;
                t->lpszText = MAKEINTRESOURCE (t->hdr.idFrom) ;
                return (0) ;
         }
         break ;

#ifdef RTR_SUPPORT
    case VIDEO_CAPTURE_NOTE_MESSAGE :
         message_printf ("%s\n", (char *) lParam) ;
         free ((void *) lParam) ;
         return (0) ;

    case CAMERA_QUESTION_MESSAGE :
         if (!rendering)
           ask_for_camera () ;
         return (0) ;
#endif

    case RENDER_FRAME_MESSAGE :
         // a real-time render has finished a frame: the render window shows the newest when it is due (pvdisplay.cpp)
         WinLegacyDisplay::FrameMessage () ;
         return (0) ;

    case RENDER_HDR_MESSAGE :
         // the render window has shown a picture in HDR for the first time: said now, or at the end of the render,
         // or when a message box may open (hdr_messages ())
         hdr_notice_due = true ;
         hdr_messages () ;
         return (0) ;

    case UNDERLAY_SHOW_MESSAGE :
         // a render asked for its window while the picture may be shown under the text of a pane instead
         // (WinLegacyDisplay::Show ()): it stays as it is while the picture is on show, else it is shown as a render
         // without [RenderWindow] UnderlayHideRenderWindow shows it
         if (GetRenderWindow () == NULL)
           return (0) ;
         if (UnderlayPictureOnShow ())
         {
           // remembered: a change of settings that takes the picture off show shows the window then
           if (!IsWindowVisible (GetRenderwinHandle ()))
             UnderlayKeptRenderWindowBack () ;
         }
         else
           GetRenderWindow ()->Show () ;
         return (0) ;

    case RENDER_MESSAGE :
         s = getCommandLine () ;
         if (rendering && (strlen (s) || wParam))
         {
           PovMessageBox ("Cannot accept new command - already rendering", "Warning") ;
           return (0) ;
         }
         if (main_window_hidden)
         {
           ShowWindow (main_window, SW_SHOW) ;
           ShowWindow (main_window, SW_RESTORE) ;
           if (RenderwinIsChild == false && HideRenderWithMain == true)
             if (GetRenderWindow() != NULL)
               GetRenderWindow()->Show();
           PVModifyMenu (CM_SHOWMAINWINDOW, MF_STRING, CM_SHOWMAINWINDOW, menu_text_with_key ("Minimize to System &Tray", "SystemTray").c_str ()) ;
           main_window_hidden = 0 ;
           TaskBarDeleteIcon (main_window, 0) ;
           return (0) ;
         }
         if (wParam == 0)
         {
           if (strlen (s) == 0)
             return (0) ;
           if (!restore_command_line)
             strcpy (old_command_line, command_line) ;
           restore_command_line = true ;
           strcpy (command_line, s) ;
           start_rendering (true) ;
           strcpy (command_line, old_command_line) ;
           SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
           restore_command_line = false ;
         }
         else
           handle_main_command (CM_DEMO, 0) ;
         return (0) ;

    case WM_CREATE :
         main_window = hwnd ;
         if (UnattendedStart ())
           SetProp (hwnd, SettingsDirProperty, (HANDLE) (ULONG_PTR) UnattendedTag) ;
         else if (SettingsDirGiven)
           SetProp (hwnd, SettingsDirProperty, (HANDLE) (ULONG_PTR) settings_dir_tag ()) ;
         hMainMenu = CreateMenu () ;
         build_main_menu (hMainMenu) ;           // runs before the editor exists: see build_main_menu
         SetMenu (main_window, hMainMenu) ;
         break ;

    case WM_QUERYENDSESSION :
         if (rendering)
         {
           if (MessageBox (main_window, "POV-Ray is currently rendering - do you want to stop ?", "Stop rendering ?", MB_ICONQUESTION | MB_YESNO) != IDYES)
             return (false) ;
           if (!EditCanClose (true))
             return (false) ;
           if (!quit)
             quit = time (NULL) ;
           cancel_render () ;
           return (true) ;
         }
         return (EditCanClose (true)) ;

    case WM_ENDSESSION :
         if (wParam != 0)
         {
           // an unattended start is not started again at the next logon
           if (!UnattendedStart ())
             setRunOnce () ;
           ChosenText (toolbar_combobox, SecondaryRenderIniFileSection, sizeof (SecondaryRenderIniFileSection)) ;
           if (restore_command_line)
           {
             strcpy (command_line, old_command_line) ;
             SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
             restore_command_line = false ;
           }
           write_INI_settings () ;
           EditSaveState () ;
         }
         break ;

    case WM_COMMAND :
         if ((HANDLE) lParam == toolbar_cmdline)
         {
           // need to use EN_CHANGE rather than EN_KILLFOCUS as the command-line dialog
           // will grab and possibly modify command_line before focus is lost, should it
           // be activated while the edit control has focus.
           if (HIWORD (wParam) == EN_CHANGE)
           {
             SendMessage (toolbar_cmdline, WM_GETTEXT, sizeof (command_line) - 1, (LPARAM) command_line) ;
             return (0) ;
           }
         }
         if ((HANDLE) lParam == toolbar_combobox)
         {
           if (HIWORD (wParam) == CBN_CLOSEUP)
           {
             cb_expect_selchange++ ;
             return (0) ;
           }
           if (HIWORD (wParam) == CBN_SELCHANGE)
           {
             i = SendMessage (toolbar_combobox, CB_GETCURSEL, 0, 0) ;
             if (i == SendMessage (toolbar_combobox, CB_GETCOUNT, 0, 0) - 1)
             {
               SendMessage (toolbar_combobox, CB_SETCURSEL, tb_combo_sel, 0) ;
               if (cb_expect_selchange)
               {
                 hh_aklink.pszKeywords = "Adding New Resolutions" ;
                 HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
               }
             }
             else
             {
               // the preset chosen on the toolbar is saved at once
               tb_combo_sel = i ;
               if (ChosenText (toolbar_combobox, SecondaryRenderIniFileSection, sizeof (SecondaryRenderIniFileSection)))
               {
                 PutHKCU ("General", "SecondaryINISection", SecondaryRenderIniFileSection) ;
                 size_over_line () ;
               }
             }
             cb_expect_selchange = 0 ;
             return (0) ;
           }
         }
         if (EditPassOnMessage (hwnd, message, wParam, lParam, &result))
           return (result) ;
         if (ExtensionsEnabled)
           if (LOWORD (wParam) >= CM_FIRSTGUIEXT && LOWORD (wParam) <= CM_LASTGUIEXT)
             return (ExternalMenuSelect (LOWORD (wParam))) ;
         if (handle_main_command (wParam, lParam))
           return (0) ;
         break ;

    case WM_INITMENU :
         update_pane_edit_menu () ;
         EditUpdateMenus ((HMENU) wParam) ;
         EditPassOnMessage (hwnd, message, wParam, lParam, &result) ;
         break ;

#ifdef RTR_SUPPORT
    case WM_INITMENUPOPUP :
         if ((HMENU) wParam == hVidcapMenu)
           build_video_source_menu () ;
         break ;
#endif

    case WM_ACTIVATEAPP :
         // Peek at Render ends when the program is left
         if (!wParam)
           UnderlayPeekEnd () ;
         EditPassOnMessage (hwnd, message, wParam, lParam, &result) ;
         break ;

    case WM_ENTERMENULOOP :
         // a menu opens: Peek at Render ends, and its item is greyed while it may not show
         UnderlayPeekEnd () ;
         UnderlayPeekMenu (true) ;
         break ;

    case WM_EXITMENULOOP :
         // its key acts again whatever the menu showed (Windows sends no command for a greyed item's accelerator)
         UnderlayPeekMenu (false) ;
         break ;

    case WM_TIMER :
         if (!BackendFailedFlag && Session.BackendFailed())
         {
           BackendFailedFlag = true;
           if (rendering)
           {
             rendering = false;
             update_menu_for_render (false) ;
             PVEnableMenuItem (CM_FILERENDER, MF_DISABLED) ;
             PVEnableMenuItem (CM_STOPRENDER, MF_DISABLED) ;
             SendMessage (toolbar_window, TB_HIDEBUTTON, (WPARAM) CM_FILERENDER, MAKELONG (0, 0)) ;
             SendMessage (toolbar_window, TB_HIDEBUTTON, (WPARAM) CM_STOPRENDER, MAKELONG (0, 0)) ;
             status_buffer [0] = '\0' ;
             say_status_message (StatusMessage, "Render backend Failed - please re-start POV-Ray");
             delay_next_status = 2500;
             buffer_message (mFatal, "Render backend Failed - please re-start POV-Ray\n") ;
             if (render_complete_sound_enabled)
               PlaySound (render_error_sound, NULL, SND_ASYNC | SND_NODEFAULT) ;
           }
         }
         if (rendering && !Session.BackendFailed() && Session.GetPercentComplete() != LastRenderPercentage)
         {
           LastRenderPercentage = Session.GetPercentComplete();
           if (GetRenderWindow() != NULL)
           {
             sprintf (str, "%d%% complete", LastRenderPercentage) ;
             GetRenderWindow()->SetCaption(str);
           }
           if (main_window_hidden)
           {
             sprintf (str, "POV-Ray [%d%% complete] (Restore: DblClk ; Menu: Mouse2)", LastRenderPercentage) ;
             TaskBarModifyIcon (main_window, 0, str) ;
           }
           SendMessage (StatusPanelItems [IDC_STATUS_PROGRESS].hwnd, PBM_SETPOS, (WPARAM) LastRenderPercentage, 0) ;
           SetCaption (NULL) ;
         }
         if (delay_next_status)
         {
           delay_next_status -= 250 ;
           if (delay_next_status < 0)
             delay_next_status = 0 ;
         }
         if (status_buffer [0] != '\0' && delay_next_status == 0)
         {
           say_status_message (StatusMessage, status_buffer) ;
           status_buffer [0] = '\0' ;
         }

         memInfo.cb = sizeof(memInfo);
         GetProcessMemoryInfo(GetCurrentProcess(), &memInfo, sizeof(memInfo));
         status_printf(StatusMem, "\t%uMB", (unsigned int) (memInfo.WorkingSetSize / 1048576));
         if (TrackMem && memInfo.WorkingSetSize > PeakMem)
           PeakMem = memInfo.WorkingSetSize;

         // NOTE: if we ever change the timer rate, we need to update the editor code too.
         EditPassOnMessage (hwnd, message, wParam, lParam, &result) ;
         // the status line's text about an earlier picture under the text, put up again if something cleared it
         UnderlayStatusTick () ;
         if (timer_ticks++ % 4 != 3)
           break ;
         seconds++ ;

#if POV_RAY_HAS_UPDATE_CHECK
         if (seconds % 600 == 0)
           DoUpdateCheck () ;
#endif

         ExternalEvent (EventTimer, seconds) ;
         if (MenuBarDraw)
         {
           DrawMenuBar (main_window) ;
           MenuBarDraw = false ;
         }
         if (!rendering)
           QueueDue = true ;
         else
         {
           PrintRenderTimes (false, false) ;
           if (seconds % 10 == 0)
           {
             // the computer has been in use until now, as far as its own timer for going to sleep is concerned
             if (PreventSleep && !rendersleep)
               SetThreadExecutionState (ES_SYSTEM_REQUIRED) ;
             if (rendersleep)
               FlashWindow (main_window, true) ;
           }
         }
         return (0) ;

    case WM_PALETTECHANGED :
         // make sure it wasn't us who changed the palette, otherwise we can get into an infinite loop.
         if ((HWND) wParam == main_window)
           return (0) ;
         // FALL THROUGH to WM_QUERYNEWPALETTE

    case WM_QUERYNEWPALETTE :
         if (hPalApp)
         {
           hdc = GetDC (main_window) ;
           oldPalette = SelectPalette (hdc, hPalApp, false) ;
           f = (RealizePalette (hdc) != 0);
           SelectPalette (hdc, oldPalette, false) ;
           ReleaseDC (main_window, hdc) ;
           if (f)
           {
             PovInvalidateRect (hwnd, NULL, true) ;
             if (GetRenderwinHandle() != NULL)
               PovInvalidateRect (GetRenderwinHandle(), NULL, true) ;
           }
         }
         return (0) ;

    case WM_SIZE :
         if (main_window_hidden)
         {
           // perhaps another process has sent us a SIZE_RESTORED or something
           if (GetRenderWindow() != NULL)
             if (RenderwinIsChild == false && HideRenderWithMain == true)
               GetRenderWindow()->Show();
           PVModifyMenu (CM_SHOWMAINWINDOW, MF_STRING, CM_SHOWMAINWINDOW, menu_text_with_key ("Minimize to System &Tray", "SystemTray").c_str ()) ;
           main_window_hidden = 0 ;
           TaskBarDeleteIcon (main_window, 0) ;
         }
         mainwin_placement.length = sizeof (WINDOWPLACEMENT) ;
         GetWindowPlacement (main_window, &mainwin_placement) ;
         SendMessage (rebar_window, WM_SIZE, wParam, lParam) ;
         SendMessage (StatusWindow, WM_SIZE, wParam, lParam) ;
         ResizeStatusBar (StatusWindow) ;
         switch (wParam)
         {
           case SIZE_MINIMIZED :
                SetCaption (rendersleep ? "POV-Ray for Windows (paused)" : "POV-Ray for Windows") ;
                if (GetRenderWindow() != NULL)
                  if (RenderwinIsChild == false && HideRenderWithMain == true)
                    GetRenderWindow()->Hide();
                ExternalEvent (EventSize, wParam) ;
                return (0) ;

           case SIZE_RESTORED :
                SendMessage (StatusWindow, WM_SIZE, wParam, lParam) ;
                s = EditGetFilename(true) ;
                if (s != NULL && *s != '\0')
                {
                  sprintf (str, rendersleep ? "POV-Ray (paused) - %s" : "POV-Ray - %s", s) ;
                  SetCaption (str) ;
                }
                else
                  SetCaption (rendersleep ? "POV-Ray for Windows (paused)" : "POV-Ray for Windows") ;
                // ***** fall through *****

           case SIZE_MAXIMIZED :
                if (GetRenderwinHandle() != NULL)
                  if (RenderwinIsChild == false && HideRenderWithMain == true)
                    ShowWindow (GetRenderwinHandle(), MakeRenderwinActive ? SW_SHOW : SW_SHOWNA) ;
                SendMessage (toolbar_window, TB_AUTOSIZE, 0, 0) ;
                if (use_toolbar && rebar_window != NULL)
                {
                  GetClientRect (rebar_window, &rect) ;
                  toolheight = rect.bottom ;
                }
                CalculateClientWindows (true) ;
                ExternalEvent (EventSize, wParam) ;
                // maximised, restored or sized: an attached render window keeps its place beside it
                FollowMainWindow (GetRenderwinHandle (), !MainSizeMove) ;
                break ;

           case SIZE_MAXHIDE :
           case SIZE_MAXSHOW :
           default :
                ExternalEvent (EventSize, wParam) ;
                return (0) ;
         }
         return (0) ;

    case WM_MOVE :
         mainwin_placement.length = sizeof (WINDOWPLACEMENT) ;
         GetWindowPlacement (main_window, &mainwin_placement) ;
         // while the user drags it, or at once when it was moved otherwise: an attached render window follows
         FollowMainWindow (GetRenderwinHandle (), !MainSizeMove) ;
         ExternalEvent (EventMove, lParam) ;
         return (0) ;

    case WM_ERASEBKGND :
         if (IsIconic (main_window))
         {
           BitBlt ((HDC) wParam, 0, 0, 36, 36, NULL, 0, 0, BLACKNESS) ;
           return (1) ;
         }
         break ;

    case WM_DROPFILES :
         DragFunction ((HDROP) wParam) ;
         return (0) ;

    case WM_CHAR :
         switch ((char) wParam)
         {
           case 0x0f : // ctrl-o
                EditBrowseFile (true) ;
                return (0) ;

           case 0x0e : // ctrl-n (close enough to shift-ctrl-n ;)
                EditOpenFile (NULL) ;
                return (0) ;
         }
         if (EditPassOnMessage (hwnd, message, wParam, lParam, &result))
           return (0) ;
         break ;

    case WM_MENUSELECT :
         if (EditPassOnMessage (hwnd, message, wParam, lParam, &result))
           return (result) ;
         handle_menu_select (wParam, lParam) ;
         return (0) ;

    case WM_SHOWWINDOW :
         break ;

    case WM_CLOSE :
         if (debugging)
           message_printf ("Close requested, rendering is %d, quit is %u\n", rendering, quit) ;
         if (rendering && !quit)
         {
           if (MessageBox (main_window,
                           "POV-Ray is currently rendering - do you want to stop ?",
                           "Stop rendering",
                           MB_ICONQUESTION | MB_YESNO) != IDYES)
           {
             if (debugging)
               message_printf ("User tells us we can't close\n") ;
             return (0) ;
           }
         }
         if (!EditCanClose (true))
         {
           if (debugging)
             message_printf ("Editor tells us we can't close\n") ;
           return (0) ;
         }
         ExternalEvent (EventClose, 0) ;
         if (timer_id != 0)
           KillTimer (main_window, timer_id) ;
         DragAcceptFiles (main_window, false) ;
         if (!rendering || quit)
         {
           DestroyWindow (main_window) ;
         }
         else
         {
           if (!quit)
             quit = time (NULL) ;
           cancel_render () ;
         }
         return (0) ;

    case WM_DESTROY :
         RemoveProp (hwnd, SettingsDirProperty) ;
         if (debugging)
           message_printf ("Destroy requested, rendering is %d, quit is %u\n", rendering, quit) ;
         if (!quit)
         {
           quit = time (NULL) ;
           if (rendering)
             cancel_render () ;
         }
         // a real-time render's frames are no longer posted to this window
         WinLegacyDisplay::FramesEnd (true) ;
         HdrShutdown () ;
         ExternalEvent (EventDestroy, 0) ;
         // the state of the program at exit, always (the choices made in menus were saved when they were made)
         ChosenText (toolbar_combobox, SecondaryRenderIniFileSection, sizeof (SecondaryRenderIniFileSection)) ;
         if (restore_command_line)
         {
           strcpy (command_line, old_command_line) ;
           SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
           restore_command_line = false ;
         }
         write_INI_settings () ;
         EditSaveState () ;
         PostQuitMessage (0) ;
         return (0) ;
  }

  return (DefWindowProc (hwnd, message, wParam, lParam)) ;
}

// the commands of the message pane's context menu that need the line clicked (returned by TrackPopupMenu, never
// sent); the others are the host's own commands, posted
#define MESSAGE_MENU_GOTO       1
#define MESSAGE_MENU_FOLDER     2
#define MESSAGE_MENU_COPYNAME   3
#define MESSAGE_MENU_COPYPATH   4

// the message pane's context menu while it is shown (its own commands' status-line help needs it: their ids are not
// command ids)
static HMENU message_menu ;

// the string of the status-line help of an item of the message pane's context menu, or 0 if Id is not one of its own
UINT message_pane_menu_help (UINT id, HMENU menu)
{
  if (menu == NULL || menu != message_menu || id < MESSAGE_MENU_GOTO || id > MESSAGE_MENU_COPYPATH)
    return (0) ;
  return (IDS_PANEMENU_GOTO + id - MESSAGE_MENU_GOTO) ;
}

// a file name as menu text: an ampersand would be taken for the mnemonic
static std::string menu_text (const std::string& s)
{
  std::string           result ;

  for (size_t i = 0 ; i < s.size () ; i++)
  {
    if (s [i] == '&')
      result += '&' ;
    result += s [i] ;
  }
  return (result) ;
}

// The message pane's context menu: on a line that refers to a file, going there, opening its folder and copying its
// name or its full path; then the pane's own commands
static void message_pane_menu (LPARAM lParam)
{
  int                   cmd ;
  bool                  keyboard ;
  bool                  hasRef ;
  bool                  empty ;
  char                  str [64] ;
  HMENU                 menu ;
  POINT                 pt ;
  std::string           text ;
  MessagePaneReference  ref ;

  if ((menu = CreatePopupMenu ()) == NULL)
    return ;
  MessagePaneFlush () ;
  // the commands that follow the focus (Find, Fold All ...) are to act on the pane
  if (MessagePaneWindow () != NULL)
    SetFocus (MessagePaneWindow ()) ;
  pt.x = (short) LOWORD (lParam) ;
  pt.y = (short) HIWORD (lParam) ;
  // from the keyboard (Shift+F10 or the menu key) the position is -1, -1: put the menu at the caret
  keyboard = pt.x == -1 && pt.y == -1 ;
  hasRef = MessagePaneGetReference (keyboard ? NULL : &pt, &ref) ;
  if (keyboard && !MessagePaneCaretPoint (&pt))
    GetCursorPos (&pt) ;
  if (hasRef)
  {
    size_t i = ref.File.find_last_of ("\\/") ;
    UINT onDisk = IsBuiltinFilePath (ASCIItoUCS2String (ref.File.c_str ())) ? MF_GRAYED : MF_ENABLED ;
    text = "&Go to \"" + menu_text (i == std::string::npos ? ref.File : ref.File.substr (i + 1)) + "\"" ;
    if (ref.Line > 0)
    {
      sprintf (str, " line %d", ref.Line) ;
      text += str ;
    }
    AppendMenu (menu, MF_STRING, MESSAGE_MENU_GOTO, text.c_str ()) ;
    AppendMenu (menu, MF_STRING | (i == std::string::npos ? MF_GRAYED : onDisk), MESSAGE_MENU_FOLDER, "Open Fold&er") ;
    AppendMenu (menu, MF_STRING, MESSAGE_MENU_COPYNAME, "Copy File &Name") ;
    AppendMenu (menu, MF_STRING | onDisk, MESSAGE_MENU_COPYPATH, "Copy F&ull Path") ;
    AppendMenu (menu, MF_SEPARATOR, 0, NULL) ;
  }
  empty = MessagePaneIsEmpty () ;
  AppendMenu (menu, MF_STRING | (MessagePaneHasSelection () ? MF_ENABLED : MF_GRAYED), CM_PANECOPY, "&Copy") ;
  AppendMenu (menu, MF_STRING | (empty ? MF_GRAYED : MF_ENABLED), CM_PANESELECTALL, "Select &All") ;
  AppendMenu (menu, MF_STRING | (empty ? MF_GRAYED : MF_ENABLED), CM_PANEFIND, "&Find ...") ;
  AppendMenu (menu, MF_SEPARATOR, 0, NULL) ;
  AppendMenu (menu, MF_STRING | (empty ? MF_GRAYED : MF_ENABLED), CM_PANEFOLDALL, "F&old All") ;
  AppendMenu (menu, MF_STRING | (empty ? MF_GRAYED : MF_ENABLED), CM_PANEUNFOLDALL, "Unfol&d All") ;
  AppendMenu (menu, MF_SEPARATOR, 0, NULL) ;
  AppendMenu (menu, MF_STRING | (empty ? MF_GRAYED : MF_ENABLED), CM_CLEARMESSAGES, "Clear &Messages") ;
  AppendMenu (menu, MF_STRING, CM_MESSAGEOPTIONS, "Message &Pane Preferences ...") ;
  message_menu = menu ;
  cmd = TrackPopupMenu (menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, pt.x, pt.y, 0, main_window, NULL) ;
  message_menu = NULL ;
  DestroyMenu (menu) ;
  switch (cmd)
  {
    case 0 :
         break ;

    case MESSAGE_MENU_GOTO :
         EditGotoFilePosition (ref.File.c_str (), ref.Line, ref.Column) ;
         break ;

    case MESSAGE_MENU_FOLDER :
         povwin::ShowFileInFolder (main_window, ref.File.c_str ()) ;
         break ;

    case MESSAGE_MENU_COPYNAME :
         copy_text_to_clipboard (ref.File.substr (ref.File.find_last_of ("\\/") + 1).c_str ()) ;
         break ;

    case MESSAGE_MENU_COPYPATH :
         copy_text_to_clipboard (ref.File.c_str ()) ;
         break ;

    default :
         // TPM_RETURNCMD sends nothing: pass the host's own commands on as the menu would have
         PostMessage (main_window, WM_COMMAND, cmd, 0) ;
         break ;
  }
}

// the state of the host's Edit menu (shown on the Messages tab), whose commands act on the message pane
static void update_pane_edit_menu (void)
{
  bool                  empty = MessagePaneIsEmpty () ;

  PVEnableMenuItem (CM_PANECOPY, MessagePaneHasSelection () ? MF_ENABLED : MF_GRAYED) ;
  PVEnableMenuItem (CM_DUMPPANE, empty ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_PANESELECTALL, empty ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_PANEFIND, empty ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_PANEFINDNEXT, empty ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_PANEFINDPREVIOUS, empty ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_PANEFOLDALL, empty ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_PANEUNFOLDALL, empty ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_CLEARMESSAGES, empty ? MF_GRAYED : MF_ENABLED) ;
}

// The message window is a container for the message pane (cmedit\msgpane.cpp), a Scintilla window filling it. The
// editor places and shows the container as before.
LRESULT CALLBACK PovMessageWndProc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_SIZE :
         MessagePaneResize (LOWORD (lParam), HIWORD (lParam)) ;
         return (0) ;

    case WM_SETFOCUS :
         if (MessagePaneWindow () != NULL)
           SetFocus (MessagePaneWindow ()) ;
         return (0) ;

    case WM_ERASEBKGND :
         return (1) ;

    case WM_NOTIFY :
         MessagePaneNotify ((const NMHDR *) lParam) ;
         return (0) ;

    case WM_CONTEXTMENU :
         message_pane_menu (lParam) ;
         return (0) ;

    case WM_DESTROY :
         MessagePaneDestroyed () ;
         break ;
  }
  return (DefWindowProc (hwnd, message, wParam, lParam)) ;
}

INT_PTR CALLBACK PovStatusPanelDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         MoveWindow (hDlg, 0, 0, ScaleForDpi (204, main_dpi), ScaleForDpi (41, main_dpi), false) ;
         SetupStatusPanel (hDlg) ;
         SetStatusPanelItemText (IDC_STATUS_DATA_FRAME, "N/A") ;
         return (false) ;
  }
  return (false) ;
}

// Who built this program, as the About box says it and, in brief, as its details do.
#if POV_RAY_IS_OFFICIAL
static const char       AboutBuild [] = DISTRIBUTION_MESSAGE_1 ;
static const char       AboutBuildBrief [] = DISTRIBUTION_MESSAGE_1 ;
#elif POV_RAY_IS_SEMI_OFFICIAL
static const char       AboutBuild [] = "Development build by " BUILT_BY ". The POV-Ray Team does not officially support this version." ;
static const char       AboutBuildBrief [] = "Development build by " BUILT_BY ;
#else
// the words of the old box's picture for a build that is not the POV-Ray Team's own, with the builder's name added
static const char       AboutBuild [] = "Third-party build by " BUILT_BY ". This version was built by a party other than "
                                        "Persistence of Vision Raytracer Pty. Ltd. and may differ from official versions. "
                                        "Please refer to the distributing party for support." ;
static const char       AboutBuildBrief [] = "Third-party build by " BUILT_BY ;
#endif

// The legal notices the license asks an interactive program to show: no warranty, and the license it comes under. In
// the words of the old box's picture; where the license can be read is said after it, by the form the box takes.
static const char       AboutLegal [] = "This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; "
                                        "without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. "
                                        "It is licensed under the terms of the GNU Affero General Public License, version 3 (AGPL3)." ;

// The license: the help file's topic or, where the help file is missing or does not open, the text built into the
// program, in a viewer that belongs to `owner`.
static void ShowLicense (HWND owner)
{
  struct stat           st ;

  if (stat (engineHelpPath, &st) == 0)
  {
    hh_aklink.pszKeywords = "POV-Ray License" ;
    if (HtmlHelp (main_window, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink))
      return ;
  }
  DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_VIEW), owner, (DLGPROC) PovLegalDialogProc, (LPARAM) owner) ;
}

// What "Copy details" in the About box puts on the clipboard: the lines a problem report should begin with.
static std::string AboutDetails (void)
{
  char                  str [512] ;
  char                  cpu [128] = "" ;
  HKEY                  key ;
  DWORD                 len ;
  SYSTEM_INFO           sysinfo ;
  MEMORYSTATUSEX        mem ;
  std::string           s ;

  s = "POV-Ray for Windows " POV_RAY_VERSION_INFO "\r\n" ;
  s += AboutBuildBrief ;
  s += "\r\n" ;

  GetNativeSystemInfo (&sysinfo) ;
  sprintf (str, "Windows %u.%u, build %u (%s)\r\n", (unsigned) version_info.dwMajorVersion, (unsigned) version_info.dwMinorVersion,
           (unsigned) version_info.dwBuildNumber,
           sysinfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ? "x64" :
           sysinfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64 ? "ARM64" :
           sysinfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL ? "x86" : "other") ;
  s += str ;

  if (RegOpenKeyEx (HKEY_LOCAL_MACHINE, "HARDWARE\\Description\\System\\CentralProcessor\\0", 0, KEY_READ, &key) == ERROR_SUCCESS)
  {
    len = sizeof (cpu) - 1 ;
    if (RegQueryValueEx (key, "ProcessorNameString", 0, NULL, (BYTE *) cpu, &len) != ERROR_SUCCESS)
      cpu [0] = '\0' ;
    cpu [sizeof (cpu) - 1] = '\0' ;
    RegCloseKey (key) ;
  }
  // the name comes padded with blanks
  for (size_t n = strlen (cpu) ; n > 0 && cpu [n - 1] == ' ' ; n--)
    cpu [n - 1] = '\0' ;
  sprintf (str, "Processor: %s, %u logical processors (%s)\r\n", cpu [0] != '\0' ? cpu : "unknown",
           (unsigned) sysinfo.dwNumberOfProcessors, CPUInfo::GetFeatures ().c_str ()) ;
  s += str ;

  mem.dwLength = sizeof (MEMORYSTATUSEX) ;
  if (GlobalMemoryStatusEx (&mem))
  {
    sprintf (str, "Memory: %u GB\r\n", (unsigned) ((mem.ullTotalPhys + (1 << 29)) >> 30)) ;
    s += str ;
  }

  sprintf (str, "Display scaling: %d%% (%d dpi)\r\n", MulDiv (main_dpi, 100, 96), main_dpi) ;
  s += str ;

#ifdef TRY_OPTIMIZED_NOISE
  s += "Noise functions: " + selectedNoiseFunc + "\r\n" ;
#endif
  return (s) ;
}

// The About box asks for this while it is open; `box` owns whatever opens.
static bool AboutChosen (HWND box, AboutBoxChoice choice)
{
  switch (choice)
  {
    case abLicense :
         ShowLicense (box) ;
         break ;

    case abCredits :
         // by its place in the help file: the index has no entry for "Contributors to POV-Ray"
         HtmlHelp (NULL, (std::string (engineHelpPath) + "::/t2_5.html#t2_5_6").c_str (), HH_DISPLAY_TOPIC, 0) ;
         break ;

    case abLibraries :
         hh_aklink.pszKeywords = "Support Library Licenses" ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         break ;

    case abWebSite :
         ShellExecute (NULL, NULL, "https://www.povray.org/", NULL, NULL, SW_SHOWNORMAL) ;
         break ;

    case abReportProblem :
         hh_aklink.pszKeywords = "Bug Reports" ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         break ;

    case abCopyDetails :
         return (copy_text_to_clipboard (AboutDetails ().c_str ())) ;
  }
  return (true) ;
}

void ShowAboutBox (void)
{
  static bool           showing = false ;
  struct stat           st ;
  AboutBoxInfo          info ;

  if (showing)
    return ;
  info.Owner = main_window ;
  info.Instance = hInstance ;
  info.Icon = IsWXP ? IDI_PVENGINE_XP : IDI_PVENGINE ;
  info.IconSize = SystemMetricForDpi (SM_CXICON, main_dpi) ;
  info.Name = "POV-Ray for Windows" ;
  info.Version = "Version " POV_RAY_VERSION ;
  info.Build = AboutBuild ;
  info.Copyright = POV_RAY_COPYRIGHT ;
  info.Legal = AboutLegal ;
  info.LicenseElsewhere = "You may view a copy of the license with POV-Ray License in the Help menu." ;
  info.HelpLinks = stat (engineHelpPath, &st) == 0 ;
  info.UpdateCheck = POV_RAY_HAS_UPDATE_CHECK != 0 ;
  info.Chosen = AboutChosen ;

  showing = true ;
  bool check = ShowAboutDialog (info) ;
  showing = false ;

  // as the Help menu's own command does it, now that the box is out of the way
  if (check)
    handle_main_command (CM_CHECKUPDATENOW, 0) ;
}

/**************************************************************************************/
/*                                 END OF WINDOW PROCEDURES                           */
/**************************************************************************************/

int register_classes (void)
{
  WNDCLASSEX  wc ;

  // the parameter to RegisterClass is considered CONST, so we
  // can assume that the structure is not changed by the calls.
  wc.cbSize        = sizeof (wc) ;
  wc.hIconSm       = NULL ;
  wc.cbClsExtra    = 0 ;
  wc.cbWndExtra    = 0 ;
  wc.hInstance     = hInstance ;
  wc.lpszMenuName  = NULL ;
  wc.hbrBackground = NULL ;

  // Register the main window class.
  wc.style         = CS_BYTEALIGNCLIENT ;
  wc.lpfnWndProc   = PovMainWndProc ;
  wc.hIcon         = ourIcon ;
  wc.hCursor       = LoadCursor (NULL, IDC_ARROW) ;
  wc.lpszClassName = PovMainWinClass ;
  if (RegisterClassEx (&wc) == false)
    return (false) ;

  // Register the message window class.
  wc.style         = CS_BYTEALIGNCLIENT ;
  wc.lpfnWndProc   = PovMessageWndProc ;
  wc.hIcon         = NULL ;
  wc.hCursor       = LoadCursor (NULL, IDC_ARROW) ;
  wc.lpszClassName = PovMessageWinClass ;
  if (RegisterClassEx (&wc) == false)
    return (false) ;

  // Register the render window classes
  wc.style         = CS_BYTEALIGNCLIENT ;
  wc.lpfnWndProc   = WinLegacyDisplay::StaticWindowProc ;
  wc.hIcon         = renderIcon ;
  wc.hCursor       = LoadCursor (NULL, IDC_CROSS) ;
  wc.hbrBackground = NULL ;
  wc.lpszClassName = PovLegacyRenderWinClass ;
  wc.cbWndExtra    = 8 ;
  if (RegisterClassEx (&wc) == false)
    return (false) ;

  return (true) ;
}

void cleanup_all (void)
{
  // TODO: nuke any render threads still running
  ExternalCleanupAll () ;
  RemoveBuiltinPresets () ;
  EditUnload () ;
  UnderlayShutdown () ;
  if (use_taskbar)
    TaskBarDeleteIcon (main_window, 0) ;
  clear_messages (false) ;
  clear_dir_restrictions () ;
  display_cleanup (true) ;
  if (hBmpRendering != NULL)
    DeleteObject (hBmpRendering) ;
  if (hBmpIcon != NULL)
    DeleteObject (hBmpIcon) ;
  if (hMenuBar)
    DestroyMenu (hMenuBar) ;
  if (hMainMenu)
    DestroyMenu (hMainMenu) ;
  if (hPopupMenus)
    DestroyMenu (hPopupMenus) ;
  if (hPalApp)
    DeleteObject (hPalApp) ;
  if (tab_font)
    DeleteObject (tab_font) ;
  if (ourIcon)
    DestroyIcon (ourIcon) ;
  if (renderIcon)
    DestroyIcon (renderIcon) ;

  UnregisterClass (PovLegacyRenderWinClass, hInstance) ;
  UnregisterClass (PovMessageWinClass, hInstance) ;
  UnregisterClass (PovMainWinClass, hInstance) ;
}

#ifdef _MSC_VER
void LZTimerOn (void)
{
  if (!QueryPerformanceCounter ((LARGE_INTEGER *) &PerformanceCounter1))
    PerformanceCounter1 = 0 ;
}

void LZTimerOff (void)
{
  if (!QueryPerformanceCounter ((LARGE_INTEGER *) &PerformanceCounter2))
    PerformanceCounter2 = 0 ;
}

ulong LZTimerCount (void)
{
  if (PerformanceCounter1 == 0 || PerformanceCounter2 < PerformanceCounter1)
    return (0) ;
  return ((ulong) ((PerformanceCounter2 - PerformanceCounter1) / PerformanceScale)) ;
}

__int64 LZTimerRawCount (void)
{
  if (PerformanceCounter1 == 0 || PerformanceCounter2 < PerformanceCounter1)
    return (0) ;
  return (PerformanceCounter2 - PerformanceCounter1) ;
}
#endif // #ifdef _MSC_VER

}

static void __cdecl newhandler (void)
{
  throw std::bad_alloc () ;
}

using namespace povwin ;

void GenerateDumpMeta(bool brief)
{
  char                  str[128];
  char                  *s = DumpMeta;
  char                  *InstalledOn ;
  HDC                   hdc ;
  HKEY                  key ;
  DWORD                 len;
  DWORD                 header = 0 ;
  DWORD                 n ;
  SYSTEM_INFO           sysinfo ;
  OSVERSIONINFO         version_info ;
  MEMORYSTATUSEX        mem_status ;

  GetNativeSystemInfo(&sysinfo) ;
  if (!brief)
  {
    InstalledOn = GetInstallTime () ;
    s += sprintf(s, "installdate=%s\n", InstalledOn) ;
  }
  s += sprintf(s, "cpuarchitecture=%u\n", (DWORD) sysinfo.wProcessorArchitecture) ;
  s += sprintf(s, "numberofcpus=%u\n", sysinfo.dwNumberOfProcessors) ;
  s += sprintf(s, "processortype=%u\n", sysinfo.dwProcessorType) ;
  s += sprintf(s, "processorlevel=%u\n", (DWORD) sysinfo.wProcessorLevel) ;
  s += sprintf(s, "processorrevision=%u\n", (DWORD) sysinfo.wProcessorRevision) ;

  if (RegOpenKeyEx (HKEY_LOCAL_MACHINE, "HARDWARE\\Description\\System\\CentralProcessor\\0", 0, KEY_READ, &key) == ERROR_SUCCESS)
  {
    len = sizeof (n) ;
    if (RegQueryValueEx (key, "~MHZ", 0, NULL, (BYTE *) &n, &len) == ERROR_SUCCESS)
      s += sprintf(s, "cpufrequency=%u\n", n) ;

    len = sizeof (n) ;
    if (RegQueryValueEx (key, "FeatureSet", 0, NULL, (BYTE *) &n, &len) == ERROR_SUCCESS)
      s += sprintf(s, "cpufeatureset=%u\n", n) ;

    len = sizeof (str) ;
    if (RegQueryValueEx (key, "ProcessorNameString", 0, NULL, (BYTE *) str, &len) == ERROR_SUCCESS)
      s += sprintf(s, "cpuname=%s\n", str) ;

    len = sizeof (str) ;
    if (RegQueryValueEx (key, "Identifier", 0, NULL, (BYTE *) str, &len) == ERROR_SUCCESS)
      s += sprintf(s, "cpuidentifier=%s\n", str) ;

    len = sizeof (str) ;
    if (RegQueryValueEx (key, "VendorIdentifier", 0, NULL, (BYTE *) str, &len) == ERROR_SUCCESS)
      s += sprintf(s, "cpuvendoridentifier=%s\n", str) ;

    RegCloseKey (key) ;
  }

  version_info.dwOSVersionInfoSize = sizeof (OSVERSIONINFO) ;
  GetVersionEx (&version_info) ;
  s += sprintf(s, "osversion=%u.%u\n", version_info.dwMajorVersion, version_info.dwMinorVersion) ;
  s += sprintf(s, "osbuild=%u\n", version_info.dwBuildNumber) ;
  s += sprintf(s, "csdversion=%s\n", version_info.szCSDVersion) ;

  if (!brief)
  {
    hdc = GetDC (NULL) ;
    s += sprintf(s, "bitsperpixel=%u\n", GetDeviceCaps (hdc, BITSPIXEL)) ;
    s += sprintf(s, "horzres=%u\n", GetDeviceCaps (hdc, HORZRES)) ;
    s += sprintf(s, "vertres=%u\n", GetDeviceCaps (hdc, VERTRES)) ;
    ReleaseDC (NULL, hdc) ;
  }

  mem_status.dwLength = sizeof (MEMORYSTATUSEX) ;
  GlobalMemoryStatusEx(&mem_status) ;
  s += sprintf(s, "physicalmemory=%I64u\n", mem_status.ullTotalPhys) ;
}

bool WriteDumpMeta(struct _EXCEPTION_POINTERS *ExceptionInfo, const char *filename)
{
  FILE          *f;
  PCONTEXT      c = ExceptionInfo->ContextRecord ;
  static char   fn[_MAX_PATH];

  strcpy(fn, filename);
  strcat(fn, ".metadata");

  if ((f = fopen(fn, "wt")) == NULL)
    return false;
  fwrite(DumpMeta, strlen(DumpMeta), 1, f);
  fprintf(f, "faulttype=%u\n", ExceptionInfo->ExceptionRecord->ExceptionCode);
#ifdef _WIN64
  fprintf(f, "faultaddress=%I64u\n", ExceptionInfo->ContextRecord->Rip);
  fprintf(f, "faultplatform=win64\n");
#else
  fprintf(f, "faultaddress=%u\n", ExceptionInfo->ContextRecord->Eip);
  fprintf(f, "faultplatform=win32\n");
#endif
  fprintf(f, "povversion=%s\n", POV_RAY_SOURCE_VERSION) ;
  fprintf(f, "compilerversion=%s\n", POV_COMPILER_VER) ;
  fprintf(f, "platformversion=%s\n", POVRAY_PLATFORM_NAME) ;
  fprintf(f, "remotesession=%u\n", GetSystemMetrics(SM_REMOTESESSION)) ;
  fclose(f);
  return true;
}

// TODO: re-write this!!!
char *WriteDump(struct _EXCEPTION_POINTERS *pExceptionInfo, bool full, long timestamp)
{
  // firstly see if dbghelp.dll is around and has the function we need
  // look next to the EXE first, as the one in System32 might be old
  // (e.g. Windows 2000)
  HMODULE hDll = NULL;
  static char szDbgHelpPath[_MAX_PATH];

  if (GetModuleFileName(NULL, szDbgHelpPath, _MAX_PATH ))
  {
    char *pSlash  = findLastPathSeparator( szDbgHelpPath );
    if (pSlash)
    {
      strcpy( pSlash+1, "DBGHELP.DLL" );
      hDll = ::LoadLibrary( szDbgHelpPath );
    }
  }

  if (hDll==NULL)
  {
    // load any version we can
    hDll = ::LoadLibrary( "DBGHELP.DLL" );
  }

  LPCTSTR szResult = NULL;

  if (hDll)
  {
    MINIDUMPWRITEDUMP pDump = (MINIDUMPWRITEDUMP)::GetProcAddress( hDll, "MiniDumpWriteDump" );
    if (pDump)
    {
      char szScratch [_MAX_PATH];
      static char szDumpPath[_MAX_PATH];

      if (full)
        sprintf(szScratch, "POV-Ray-" POV_RAY_VERSION "-%08X.dmp", timestamp);
      else
        sprintf(szScratch, "POV-Ray-" POV_RAY_VERSION "-%08X.minidump", timestamp);

      // work out a good place for the dump file, with room for its name and for the ".metadata" of WriteDumpMeta
      DWORD room = _MAX_PATH - (DWORD) strlen(szScratch) - 10;
      DWORD len = GetTempPath(room, szDumpPath);
      if (len == 0 || len >= room)
        _tcscpy( szDumpPath, "c:\\" );

      _tcscat( szDumpPath, szScratch );

      // create the file
      HANDLE hFile = ::CreateFile( szDumpPath, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );

      if (hFile!=INVALID_HANDLE_VALUE)
      {
        _MINIDUMP_EXCEPTION_INFORMATION ExInfo;

        ExInfo.ThreadId = ::GetCurrentThreadId();
        ExInfo.ExceptionPointers = pExceptionInfo;
        ExInfo.ClientPointers = NULL;

        // write the dump
        BOOL bOK = pDump(GetCurrentProcess(),
                         GetCurrentProcessId(),
                         hFile,
                         full ? MiniDumpWithFullMemory :
                                (MINIDUMP_TYPE)(MiniDumpWithDataSegs|MiniDumpWithHandleData|MiniDumpWithIndirectlyReferencedMemory), &ExInfo, NULL, NULL );
        ::CloseHandle(hFile);
        if (bOK)
        {
          if (!WriteDumpMeta(pExceptionInfo, szDumpPath))
          {
            MessageBox (main_window, "Failed to save dump metadata file", "POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION);
            return NULL;
          }
          return szDumpPath;
        }
        sprintf( szScratch, "Failed to save dump file to '%s' (error %d)", szDumpPath, GetLastError() );
        MessageBox (main_window, szScratch, "POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION);
        return NULL;
      }
      sprintf( szScratch, "Failed to create dump file '%s' (error %d)", szDumpPath, GetLastError() );
      MessageBox (main_window, szScratch, "POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION);
      return NULL;
    }
    MessageBox (main_window, "Sorry, DBGHELP.DLL is too old - cannot create dump.", "POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION);
    return NULL;
  }
  MessageBox (main_window, "Sorry, we can't locate DBGHELP.DLL - cannot create dump.", "POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION);
  return NULL;
}

#ifdef BUILD_AVX2
void NoAVX2 (void)
{
  MessageBox (NULL,
              "This build of POV-Ray requires that your processor provides AVX2 support.\n"
              "Please use the standard non-AVX2 version of POV-Ray on this computer.",
              "POV-Ray for Windows",
              MB_ICONSTOP | MB_OK) ;
  std::exit (-1) ;
}

inline void TestAVX2 (void)
{
  if (!CPUInfo::SupportsAVX2())
    NoAVX2();
}
#endif // BUILD_AVX2

#ifdef BUILD_AVX
void NoAVX (void)
{
  MessageBox (NULL,
              "This build of POV-Ray requires that your processor provides AVX support.\n"
              "Please use the standard non-AVX version of POV-Ray on this computer.",
              "POV-Ray for Windows",
              MB_ICONSTOP | MB_OK) ;
  std::exit (-1) ;
}

inline void TestAVX (void)
{
  if (!CPUInfo::SupportsAVX())
    NoAVX();
}
#endif // BUILD_AVX

#ifdef BUILD_SSE2
void NoSSE2 (void)
{
  MessageBox (NULL,
              "This build of POV-Ray requires that your processor provides SSE2 support.\n"
              "Please use the standard non-SSE2 version of POV-Ray on this computer.",
              "POV-Ray for Windows",
              MB_ICONSTOP | MB_OK) ;
  std::exit (-1) ;
}

inline void TestSSE2 (void)
{
  if (HaveVistaOrLater())
  {
    // Use the canonical test.
    if (!CPUInfo::SupportsSSE2())
      NoSSE2();
  }
  else
  {
    // On Windows XP (and presumably also Windows Server 2003), the canonical test does not seem
    // to work properly for yet unknown reasons, so we test for support the dirty way by trying to
    // actually execute an SSE2 instruction.
    __try
    {
      __asm { movapd xmm0, xmm1 }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
      NoSSE2();
    }
  }
}
#endif // BUILD_SSE2

void InvalidParameterHandler(const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t pReserved)
{
  throw POV_EXCEPTION(kParamErr, "Run-Time Library Invalid Parameter Handler invoked");
}

// A file association's start: a command line that is the quoted name of an existing file and nothing else. That file is
// opened for editing, and preparse_commandline never sees the line. Name gets the name without the quotes.
static bool sole_quoted_file (const char *CmdLine, char *Name)
{
  size_t      n = strlen (CmdLine) ;

  if (n < _MAX_PATH && n > 2 && CmdLine [0] == '"' && CmdLine [n - 1] == '"')
  {
    memcpy (Name, CmdLine + 1, n - 2) ;
    Name [n - 2] = '\0' ;
    return (fileExists (Name)) ;
  }
  return (false) ;
}

int PASCAL WinMain (HINSTANCE hInst, HINSTANCE hPrev, LPSTR szCmdLine, int sw)
{
#ifdef BUILD_SSE2
  TestSSE2();
#endif
#ifdef BUILD_AVX
  TestAVX();
#endif
#ifdef BUILD_AVX2
  TestAVX2();
#endif

  int                   show_state ;
  int                   i ;
  int                   w, h ;
  char                  str [_MAX_PATH * 2] ;
  char                  *s = szCmdLine ;
  bool                  exit_loop = false ;
  bool                  firstStart ;
  unsigned              n ;
  MSG                   msg ;
  HDC                   hDC ;
  RECT                  rect ;
  HWND                  hwnd ;
  DWORD                 help_cookie ;
  DWORD                 threadId = 0 ;
  DWORD                 threadParam = 0 ;
  HBITMAP               hBMP ;
  SYSTEM_INFO           sysinfo ;
  WINDOWPLACEMENT       placement ;

  // REMINDER: don't try to write to the message pane until initialise_message_display() has been called.

  _set_invalid_parameter_handler(InvalidParameterHandler);

#ifdef _DEBUG
  _unlink ("c:\\temp\\povdebug.txt") ;
  _unlink ("c:\\temp\\povmem.txt") ;
#endif

  GenerateDumpMeta(false);
  std::set_new_handler(newhandler) ;
  SetUnhandledExceptionFilter(ExceptionHandler);

  // need this now to set virtual_screen_width etc., in case we display a dialog
  // before the main setup (we call it again once we've read the INI file).
  detect_graphics_config () ;

#ifdef RTR_SUPPORT
  // messages from the video capture code reach the message pane through the main window
  SetVideoNotifier (VideoCaptureNote) ;
#endif

  try
  {
    CreateFrontend();
  }
  catch (pov_base::Exception& e)
  {
    sprintf (str, "Failed to initialize frontend: %s", e.what()) ;
    MessageBox (NULL, str, "POV-Ray Critical Error", MB_ICONSTOP) ;
    return (1) ;
  }

  hInstance = hInst ;
  hMainThread = GetCurrentThread () ;

  GetSystemInfo (&sysinfo) ;
  ThreadCount = sysinfo.dwNumberOfProcessors ;
  NumberOfCPUs = sysinfo.dwNumberOfProcessors ;

  while (*s == ' ' || *s == '\t')
    s++ ;
  if (_stricmp (s, "/install") == 0 || _strnicmp (s, "/install ", 9) == 0 || _stricmp (s, "/qinstall") == 0 || _strnicmp (s, "/qinstall ", 10) == 0)
  {
    bool quiet = s [1] == 'q' || s [1] == 'Q' ;
    while (*s && *s != ' ')
      s++ ;
    argv[1] = argv[2] = NULL;
    parse_commandline(s);
    return (InstallSettings (argv[1], argv[2], quiet)) ;
  }

  // /INIDIR: this instance's settings in a folder of their own, decided before anything reads or writes them
  char givenDir [_MAX_PATH] ;
  int given = preparse_settings_dir (szCmdLine, givenDir, sizeof (givenDir)) ;
  if (given < 0)
    return (1) ;

  // /EXIT, /DEMO, /BENCHMARK: whether this start is unattended (UnattendedStart), known from here on, before anything
  // shows a message or writes a setting; preparse_commandline sets the same flags later
  UnattendedCommandLine = !sole_quoted_file (szCmdLine, str) && preparse_unattended (szCmdLine) ;

  // A name with characters that the code page lacks has become another one on its way into szCmdLine, perhaps that of
  // another file: nothing is done with it. (An unattended start waits for nobody, and fails with that name.)
  const std::vector<std::wstring> changed = ChangedArguments (GetCommandLineW ()) ;
  if (!UnattendedCommandLine && !changed.empty ())
  {
    SayNotUsable (NULL, changed) ;
    return (1) ;
  }

  // an unattended start creates nothing: it takes a given folder as it finds it
  if (given > 0 && !set_settings_dir (givenDir, !UnattendedCommandLine))
    return (1) ;

  // Where the program's own files, the documents and the settings are, the question about an earlier version's
  // settings, and a new settings folder's first file. The registry is only read, and no missing entry stops the
  // program. The editor's settings are taken over by the editor itself (InitialiseEditor in pvedit.cpp).
  if (!set_up_places ())
    return (1) ;

  sprintf (DefaultRenderIniFileName, "%spovray.ini", SettingsPath) ;
  GetModuleFileName (hInst, str, sizeof (str) - 1) ;
  splitpath (str, modulePath, NULL) ;
  validatePath (modulePath) ;

  sprintf (engineHelpPath, "%shelp\\povray.chm", BinariesPath) ;
  HtmlHelp (NULL, NULL, HH_INITIALIZE, (DWORD_PTR) &help_cookie) ;
  memset (&hh_aklink, 0, sizeof (hh_aklink)) ;
  hh_aklink.cbStruct = sizeof (hh_aklink) ;
  hh_aklink.fIndexOnFail = true ;
  hh_aklink.pszWindow = "POV-Ray Help" ;

  SHGetFolderPath (NULL, CSIDL_FONTS, NULL, SHGFP_TYPE_CURRENT, FontPath) ;

  one_instance = GetHKCU("General", "OneInstance", 1) != 0 ;
  // an unattended start runs as an instance of its own, also beside another on the same settings folder: it could not
  // pass its command line on (preparse_instance_commandline refuses /EXIT, /DEMO, /BENCHMARK) and it writes nothing
  if (!UnattendedStart () && (hwnd = find_instance ()) != NULL)
  {
    if (one_instance)
    {
      if (IsIconic (hwnd))
        ShowWindow (hwnd, SW_RESTORE) ;
      SetForegroundWindow (hwnd) ;
      FeatureNotify ("OneInstanceSet",
                     "POV-Ray - 'Keep Single Instance' Feature",
                     "You have started POV-Ray for Windows while another copy is running, "
                     "and the 'Keep Single Instance' option is turned on (see Options menu). "
                     "In this case the other copy is activated rather than starting a new "
                     "instance of the program.\n\nClick &Help for information on this feature.",
                     "Keep Single Instance",
                     false) ;

      // special case: there's a chance we're being called as a result of a windows file association
      // default, which allows users to associate POV-Ray with arbitrary files. in this case, no
      // /EDIT or /RENDER verb will be present; just the filename. what we do here is see if the
      // passed string is a real file by calling fileExists(). if it is, then we assume /EDIT is
      // desired.
      n = strlen(szCmdLine);
      if (n < _MAX_PATH && n > 2 && szCmdLine[0] == '"' && szCmdLine[n - 1] == '"')
      {
        memcpy(str, szCmdLine + 1, n - 2);
        str[n - 2] = '\0';
        if (fileExists(str))
        {
          FeatureNotify ("EditByDefault",
                          "POV-Ray - Filename passed on command-line",
                          "Quoted filenames which are the sole command-line parameter are now "
                          "opened in the editor by default. If you wish to render them instead "
                          "please pass the /RENDER switch, provide more than one parameter, or "
                          "use single quotes around the path.\n\n"
                          "Click &Help for more information.",
                          "associations", false) ;
          add_edit_file(str);
          szCmdLine = "";
        }
      }

      SetForegroundWindow (hwnd) ;
      if ((s = preparse_instance_commandline (szCmdLine)) != NULL)
      {
        parse_commandline(s);
        if (argc > 1)
        {
          PovMessageBox ("Only /EDIT and /RENDER may be passed to previous instance", "Commandline processing error") ;
          return (1) ;
        }
        COPYDATASTRUCT cd ;
        cd.dwData = EDIT_FILE ;
        for (i = 0 ; i < EditFileCount ; i++)
        {
          s = EditFiles [i] ;
          if ((isalpha (s [0]) && s [1] == ':') || (isPathSeparator(s [0]) && isPathSeparator(s [1])) || IsBuiltinFilePath (ASCIItoUCS2String (s)))
          {
            cd.cbData = (int) strlen (s) + 1 ;
            cd.lpData = s ;
          }
          else
          {
            GetCurrentDirectory (sizeof (str), str) ;
            if (!isPathSeparator(s [0]))
            {
              strcat (str, "\\") ;
              strcat (str, s) ;
            }
            else
              strcpy (str + 2, s) ;
            cd.cbData = (int) strlen (str) + 1 ;
            cd.lpData = str ;
          }
          SendMessage (hwnd, WM_COPYDATA, NULL, (LPARAM) &cd) ;
          free (EditFiles [i]) ;
          EditFiles [i] = NULL ;
        }
        EditFileCount = 0 ;
        if (render_requested)
        {
          cd.dwData = RENDER_FILE ;
          s = requested_render_file ;
          if ((isalpha (s [0]) && s [1] == ':') || (isPathSeparator(s [0]) && isPathSeparator(s [1])))
          {
            cd.cbData = (int) strlen (s) + 1 ;
            cd.lpData = s ;
          }
          else
          {
            GetCurrentDirectory (sizeof (str), str) ;
            if (!isPathSeparator(s [0]))
            {
              strcat (str, "\\") ;
              strcat (str, s) ;
            }
            else
              strcpy (str + 2, s) ;
            cd.cbData = (int) strlen (str) + 1 ;
            cd.lpData = str ;
          }
          SendMessage (hwnd, WM_COPYDATA, NULL, (LPARAM) &cd) ;
        }
        SetForegroundWindow (hwnd) ;
      }
      else
        return (1) ;
      return (0) ;
    }
    else
    {
      // one_instance isn't set. we should continue as per normal.
      // however see if we need to notify the user about this.
      FeatureNotify ("OneInstanceUnset",
                     "POV-Ray - 'Keep Single Instance' Feature",
                     "You have started POV-Ray for Windows while another copy is running, "
                     "and the 'Keep Single Instance' option is turned off (see Options menu). "
                     "In this case a new instance of the program is started rather than "
                     "activating the existing instance of the program.\n\nClick &Help for more "
                     "information on this feature.",
                     "Keep Single Instance",
                     false) ;
    }
  }

  if (_strnicmp (szCmdLine, "/DEBUG", 6) == 0)
  {
    debugging = true ;
    debug_output(NULL) ;
  }

  SetThreadPriority (hMainThread, THREAD_PRIORITY_ABOVE_NORMAL) ;
  version_info.dwOSVersionInfoSize = sizeof (OSVERSIONINFO) ;
  GetVersionEx (&version_info) ;

  IsW98 = HaveWin98OrLater () ;
  IsWNT = HaveNT4OrLater () ;
  IsW2k = HaveWin2kOrLater () ;
  IsWXP = HaveWinXPOrLater () ;
  IsVista = HaveVistaOrLater () ;

  // yes, we actually used to support the windows 3.1 UI ...
  IsW95UserInterface = true ;

  ourIcon = LoadIcon (hInstance, MAKEINTRESOURCE (IsWXP ? IDI_PVENGINE_XP : IDI_PVENGINE)) ;
  renderIcon = LoadIcon (hInstance, MAKEINTRESOURCE (IsWXP ? IDI_RENDERWINDOW_XP : IDI_RENDERWINDOW)) ;

  if (hPrev == NULL)
    if (register_classes () == false)
      MessageBox (NULL, "ERROR : Could not register classes", "Error", MB_ICONSTOP) ;

  IsComCtl5 = GetDllVersion (TEXT ("comctl32.dll")) >= MAKELONG (5,0) ;
  IsComCtl6 = GetDllVersion (TEXT ("comctl32.dll")) >= MAKELONG (6,0) ;

  // need to init menus before we read INI settings
  init_menus () ;

  // need to do this before we detect the graphics config
  read_INI_settings () ;

  detect_graphics_config () ;
  main_dpi = system_dpi ;
  clear_system_palette () ;
  hPalApp = WinLegacyDisplay::CreatePalette (NULL, 0, render_bitmap_depth != 24) ;

  if (!QueryPerformanceFrequency ((LARGE_INTEGER *) &PerformanceFrequency))
    PerformanceFrequency = 0 ;
  if (PerformanceFrequency > 1999999)
    PerformanceScale = PerformanceFrequency / 1000000 ;

  // 'IsW95UserInterface' dates from when Windows 95 and NT4 were introduced
  // (at that time we still supported the old Windows 3.1 UI)
  // IsW95UserInterface = GetHKCU("General", "UseW95UserInterface", 1) != 0 ;
  IsW95UserInterface = true;
  info_render_complete = GetHKCU("Info", "RenderCompleteSound", 0) != 0 ;

  SetupFrontend();

  if (!IsW95UserInterface)
  {
    PVEnableMenuItem (CM_SHOWMAINWINDOW, MF_GRAYED) ;
    use_taskbar = false ;
  }

  GetHKCU("General", "CommandLine", "", old_command_line, sizeof (old_command_line)) ;
  strcpy (command_line, old_command_line) ;

  // special case: POV may get associated with an arbitrary file type by the user.
  // in such cases we won't be given any verbs to indicate what to do with the file,
  // and in many instances our default action (which is to assume the file is either
  // SDL or INI) is not appropriate. so we make an exception here for such cases.
  //
  // if the sole command-line parameter is a QUOTED filename referring to a file which
  // exists, we assume /EDIT is desired (this may break some scripts that assume the
  // default; in such cases the script should explicitly pass /RENDER). the shell
  // always quotes files passed in this way; by testing for the quotes we can
  // eliminate some unnecessary tests.
  // (sole_quoted_file decides it here as for UnattendedCommandLine: such a start is never unattended)
  if (sole_quoted_file (szCmdLine, str))
  {
    FeatureNotify ("EditByDefault",
                    "POV-Ray - Filename passed on command-line",
                    "Quoted filenames which are the sole command-line parameter are now "
                    "opened in the editor by default. If you wish to render them instead "
                    "please pass the /RENDER switch (or provide more than one parameter).\n\n"
                    "Click &Help for more information.",
                    "associations", false) ;
    add_edit_file(str);
    szCmdLine = "";
  }

  if ((szCmdLine = preparse_commandline (szCmdLine)) != NULL)
  {
    if (benchmark_mode)
      demo_mode = false;
    if (parse_commandline (szCmdLine) > 1 && !demo_mode && !benchmark_mode)
    {
      restore_command_line = true ;
      strncpy (command_line, szCmdLine, sizeof (command_line) - 1) ;
    }
  }

  if (debugging)
    if (_getcwd (str, sizeof (str) - 1) != NULL)
      debug_output("CWD is %s\n", str) ;

  EditInitialise (hInst) ;

  GetHKCU("General", VERSIONVAL, "[unknown]", str, sizeof (str)) ;
  if (debugging)
    // TODO REVIEW - that's not data from the registry, that's data from `pvengine.ini`.
    debug_output("Registry records version %s, and we are %s\n", str, POV_RAY_VERSION) ;

  // In determining whether we want to set the newVersion flag, we don't care about build-specific
  // stuff like compiler version or even the CPU architecture.
  s = strstr(str, "+");
  if (s != NULL)
    *s = '\0';
  if (strcmp (str, POV_RAY_SOURCE_VERSION) != 0)
    newVersion = true ;

  // what a new version does once, it does when somebody has started it to work with it. a start that renders something
  // from the command line, or runs the demo or the benchmark, leaves it for the next one.
  firstStart = newVersion ;
  if (firstStart && (argc > 1 || render_requested || exit_after_render || demo_mode || benchmark_mode))
  {
    firstStart = false ;
    newVersionPending = true ;
  }
  registerChangesFile () ;

  // the notes about the screen: not in an unattended start, which nobody is watching; they come at an ordinary start
  if (((run_count = GetHKCU("General", "RunCount", 0)) == 0 || newVersion) && !UnattendedStart ())
  {
    if (screen_depth < 8)
    {
      MessageBox (NULL,
                  "NOTE : POV-Ray for Windows was not designed to run in 16-color mode. "
                  "While the program will operate, it is recommended that you use a minimum "
                  "graphics mode of 800x600x256.",
                  "Warning - running in 16-color mode",
                  MB_ICONEXCLAMATION) ;
    }
    if (screen_width < 800)
    {
      MessageBox (NULL,
                  "NOTE : POV-Ray for Windows was not designed to run at less than 800x600.\n\n"
                  "While the program will operate, it is recommended that you use a minimum "
                  "graphics mode of 800x600x256.",
                  "Warning - running at less than 800x600",
                  MB_ICONEXCLAMATION) ;
    }
  }
  PutStateHKCU ("General", "RunCount", ++run_count) ;

  /* Create the main window */
  placement = mainwin_placement ;
  placement.length = sizeof (WINDOWPLACEMENT) ;
  w = mainwin_placement.rcNormalPosition.right - mainwin_placement.rcNormalPosition.left ;
  h = mainwin_placement.rcNormalPosition.bottom - mainwin_placement.rcNormalPosition.top ;
  if (w <= 128)
    w = ScaleForDpi (700, main_dpi) ;
  if (h <= 128)
    h = screen_height - 75 ;
  main_window = CreateWindowEx (0,
                                PovMainWinClass,
                                "POV-Ray for Windows",
                                WS_OVERLAPPEDWINDOW,
                                mainwin_placement.rcNormalPosition.left,
                                mainwin_placement.rcNormalPosition.top,
                                w,
                                h,
                                NULL,
                                NULL,
                                hInst,
                                NULL) ;

  if (main_window == NULL)
  {
    MessageBox (NULL, "ERROR : Could not create main window.", "Critical Error", MB_ICONSTOP) ;
    cleanup_all () ;
    return (1) ;
  }
  main_dpi = DpiForWindowOrSystem (main_window) ;   // its monitor's DPI under Per Monitor v2

  // HDR in the render window: its settings. For test tools only: when the environment variable POVWIN_HDR_SELFTEST
  // names a file, the presenter's self-test is run and its result written there.
  HdrInitialise (main_window, RENDER_HDR_MESSAGE) ;
  HdrSettings (RenderwinHdr, RenderwinHdrLimit) ;
  if (getenv ("POVWIN_HDR_SELFTEST") != NULL)
    HdrSelfTest (getenv ("POVWIN_HDR_SELFTEST")) ;

  EditSetNotifyBase (main_window, CM_FIRSTEDITNOTIFY) ;

  if ((StatusWindow = CreateStatusbar (main_window)) == NULL)
  {
    MessageBox (main_window, "ERROR : Could not create statusbar", "Critical Error", MB_ICONSTOP) ;
    cleanup_all () ;
    return (1) ;
  }

  if ((hBMP = LoadBitmap (hInstance, MAKEINTRESOURCE (BMP_ICON))) != NULL)
    hBmpIcon = hBMP ;

  if (lastRenderPath [0] == '\0')
  {
    sprintf (lastRenderPath, "%sScenes\\Advanced", DocumentsPath) ;
    strcpy (lastRenderName, "Biscuit.pov") ;
  }
  if (lastQueuePath [0] == '\0')
    sprintf (lastQueuePath, "%sScenes", DocumentsPath) ;
  GetHKCU("Editor", "LastPath", "", str, sizeof (str)) ;
  validatePath (lastRenderPath) ;
  if (str [0] == '\0')
    PutStateHKCU("Editor", "LastPath", lastRenderPath) ;
  if (lastRenderName [0] != '\0' && !demo_mode && !benchmark_mode)
    joinPath (source_file_name, lastRenderPath, lastRenderName) ;

  // the editor is always present: failing to create it is a start-up error, as for the message window
  if ((tab_window = InitialiseEditor (main_window, StatusWindow, BinariesPath, DocumentsPath)) == NULL)
  {
    MessageBox (NULL, "ERROR : Failed to create the editor window.", "Critical Error", MB_ICONSTOP) ;
    cleanup_all () ;
    return (1) ;
  }

  message_window = CreateWindowEx (WS_EX_CLIENTEDGE,
                                   PovMessageWinClass,
                                   "",
                                   WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                                   0,
                                   0,
                                   0,
                                   0,
                                   tab_window,
                                   NULL,
                                   hInst,
                                   NULL) ;
  if (message_window == NULL)
  {
    MessageBox (NULL, "ERROR : Could not create message window.", "Critical Error", MB_ICONSTOP) ;
    cleanup_all () ;
    return (1) ;
  }

  initialise_list_font () ;
  if (initialise_message_display ())
  {
    cleanup_all () ;
    return (1) ;
  }
  EditSetMessageWindow (message_window) ;
  msgmodel_startup_begin () ;

  if ((rebar_window = create_rebar (main_window)) == NULL)
  {
    MessageBox (main_window, "ERROR : Could not create internal window #1", "Critical Error", MB_ICONSTOP) ;
    cleanup_all () ;
    return (1) ;
  }
  if ((toolbar_window = create_toolbar (rebar_window)) == NULL)
  {
    MessageBox (main_window, "ERROR : Could not create internal window #2", "Critical Error", MB_ICONSTOP) ;
    cleanup_all () ;
    return (1) ;
  }
  if (!use_toolbar)
  {
    ShowWindow (rebar_window, SW_HIDE) ;
    toolheight = 0 ;
  }
  extract_ini_sections_ex (SecondaryRenderIniFileName, toolbar_combobox) ;
  SendMessage (toolbar_combobox, CB_ADDSTRING, 0, (LPARAM) "More Resolutions ...") ;
  tb_combo_sel = select_combo_item_ex (toolbar_combobox, SecondaryRenderIniFileSection) ;
  if (tb_combo_sel == -1)
    tb_combo_sel = 0 ;

  setup_menus () ;
  build_main_menu (hMainMenu) ;

  set_toggles () ;

  // the files an unattended start opens at start-up (the last session's, those of /EDIT, the notes of a new version):
  // one that cannot be opened is a notice in the message pane, not a message box (until the last of them, below)
  ::EditQuietOpenErrors (UnattendedStart ()) ;
  EditRestoreState (!NoRestore) ;
  set_menu_keys () ;                                // the keys of the editor's key map, in the main window's menus
  // the editor's settings are read now: its colour scheme and font, which the pane follows
  update_message_pane_style () ;
  msgmodel_set_max_lines (EditGetMessageMaxLines ()) ;

  PVEnableMenuItem (CM_RENDERHIDE, RenderwinIsChild ? MF_GRAYED : MF_ENABLED) ;
  PVEnableMenuItem (CM_RENDERACTIVE, RenderwinIsChild ? MF_GRAYED : MF_ENABLED) ;
  PVCheckMenuItem (on_completion, MF_CHECKED) ;
  PVEnableMenuItem (CM_RENDERSHOW, MF_GRAYED) ;
  PVEnableMenuItem (CM_RENDERSLEEP, MF_GRAYED) ;

  PVCheckMenuRadioItem (CM_RENDERPRIORITY_BACKGROUND, CM_RENDERPRIORITY_HIGH, render_priority) ;
  PVCheckMenuRadioItem (CM_RENDERPLACEFIRST, CM_RENDERPLACELAST, CM_RENDERPLACEFIRST + RenderwinPlacement) ;
  PVCheckMenuRadioItem (CM_RENDERSIDEAUTO, CM_RENDERSIDERIGHT, CM_RENDERSIDEAUTO + RenderwinSide) ;
  PVCheckMenuRadioItem (CM_RENDERFOLLOWMOVING, CM_RENDERFOLLOWNEVER, CM_RENDERFOLLOWMOVING + RenderwinFollow) ;
  PVCheckMenuItem (CM_RENDERDRAGSELECTS, RenderwinDragSelects ? MF_CHECKED : MF_UNCHECKED) ;
  for (int id = CM_RENDERSIDEAUTO ; id <= CM_RENDERFOLLOWNEVER ; id++)
    PVEnableMenuItem (id, RenderwinPlacement == rpWhereLeft ? MF_GRAYED : MF_ENABLED) ;
  hdr_menus () ;
  UnderlayMenus () ;

  drop_menus () ;

  PVEnableMenuItem (CM_RENDERSHOW, MF_GRAYED) ;
  PVEnableMenuItem (CM_RENDERCLOSE, MF_GRAYED) ;
  set_newuser_menus (hide_newuser_help) ;

  if (ThreadCount == 1)
  {
    PVDeleteMenuItem (CM_BENCHMARK) ;
    PVModifyMenu (CM_BENCHMARKONETHREAD, MF_STRING, CM_BENCHMARKONETHREAD, "Run &Benchmark") ;
  }

  switch (placement.showCmd)
  {
    case SW_SHOWNORMAL :
         show_state = SW_SHOW ;
         break ;

    case SW_SHOWMINIMIZED :
//       show_state = SW_SHOWMINNOACTIVE ;
         show_state = SW_SHOW ;
         break ;

    case SW_SHOWMAXIMIZED :
         show_state = SW_SHOWMAXIMIZED ;
         break ;

    default :
         show_state = SW_SHOW ;
         break ;
  }

  if (ListenMode)
    show_state = SW_HIDE ;

  placement.showCmd = show_state ;
  placement.flags = (placement.ptMinPosition.x == -1 && placement.ptMinPosition.y == -1) ? 0 : WPF_SETMINPOSITION ;
  if (placement.rcNormalPosition.right <= 0 || placement.rcNormalPosition.bottom <= 0)
  {
    placement.rcNormalPosition.right = placement.rcNormalPosition.left + listbox_xchar * 115 ;
    placement.rcNormalPosition.bottom = placement.rcNormalPosition.top + listbox_ychar * 75 ;
  }

  placement.length = sizeof (WINDOWPLACEMENT) ;
  SetWindowPlacement (main_window, &placement) ;
  if (show_state != SW_SHOWMAXIMIZED)
    FitWindowInWindow (NULL, main_window) ;

  if ((timer_id = SetTimer (main_window, 1, 250, NULL)) != 0)
    DragAcceptFiles (main_window, true) ;

  // only needed for earlier versions of common control DLL ...
  if (use_toolbar && !IsComCtl5)
  {
    hDC = GetDC (toolbar_window) ;
    GetClientRect (toolbar_window, &rect) ;
    FillRect (hDC, &rect, (HBRUSH) GetStockObject (LTGRAY_BRUSH)) ;
    ReleaseDC (toolbar_window, hDC) ;
  }

  // fixes visual glitch with ComCtl6
  if (use_toolbar && IsComCtl6)
  {
    hDC = GetDC (main_window) ;
    GetClientRect (rebar_window, &rect) ;
    FillRect (hDC, &rect, (HBRUSH) GetStockObject (LTGRAY_BRUSH)) ;
    ReleaseDC (main_window, hDC) ;
  }

  if (ExtensionsEnabled)
    LoadGUIExtensions () ;

  if (renderwin_left < 0 || renderwin_left > screen_width - 32 || renderwin_top < 0 || renderwin_top > screen_height - 32)
  {
    MONITORINFO mi;
    mi.cbSize = sizeof(MONITORINFO);
    if (GetMonitorInfo(MonitorFromWindow(main_window, MONITOR_DEFAULTTOPRIMARY), &mi))
    {
      // apply the principle of least astonishment: otherwise the render window could
      // turn up on a monitor which may be switched off or otherwise not being paid
      // attention to, with no (obvious) way for the user to move it. we make one
      // exception: if the render window is placed on the primary display, we won't
      // move it to the current display, since it's assumed the primary display is
      // always going to be visible.
        if (renderwin_left < mi.rcWork.left)
          renderwin_left = mi.rcWork.left ;
        if (renderwin_top < mi.rcWork.top)
          renderwin_top = mi.rcWork.top ;
        if (renderwin_left > mi.rcWork.right - 128)
          renderwin_left = mi.rcWork.right - 128 ;
        if (renderwin_top > mi.rcWork.bottom - 128)
          renderwin_top = mi.rcWork.bottom - 128 ;
    }
  }

  buffer_message (mIDE, "Persistence of Vision Raytracer(tm) for Windows.\n") ;
  buffer_message (mIDE, "POV-Ray for Windows is part of the POV-Ray(tm) suite of programs.\n") ;
  buffer_message (mIDE, "  This is version " POV_RAY_VERSION_INFO ".\n") ;
  buffer_message (mIDE, POV_RAY_COPYRIGHT "\n") ;
  buffer_message (mIDE, "  " DISCLAIMER_MESSAGE_1 "\n") ;
  buffer_message (mIDE, "  " DISCLAIMER_MESSAGE_2 "\n") ;
  buffer_message (mIDE, "  Select Help|About (or press Alt+B) for more information and a copy of the license.\n") ;
  buffer_message (mIDE, "The terms POV-Ray and Persistence of Vision Raytracer are trademarks of\n") ;
  buffer_message (mIDE, "  Persistence of Vision Raytracer Pty. Ltd.\n") ;
  buffer_message (mIDE, ("The editor uses " + EditorLibraries () + ".\n").c_str ()) ;
  buffer_message (mIDE, "  The licenses of all libraries are in the program's help folder, in third-party-licenses.txt.\n") ;
  if (render_bitmap_depth != 24)
  {
    buffer_message (mIDE, "\n") ;
    buffer_message (mIDE, renderwin_8bits ? "Using 8-bit dithered internal bitmap (menu setting)\n" :
                                            "Using 8-bit dithered internal bitmap (4 or 8-bit video mode)\n") ;
  }

  buffer_message (mIDE, "\n") ;
  strcpy (tool_commands [0], "notepad.exe \"%ipovray.ini\"") ;

#if !POV_RAY_IS_OFFICIAL
  WIN_PrintOtherCredits () ;
  buffer_message (mIDE, "This unofficial build is derived from the POV-Ray for Windows source code.\n") ;
#endif
  buffer_message (mDivider, "\n") ;

#ifdef TRY_OPTIMIZED_NOISE
  // TODO FIXME
  // technically we should ask the backend what it's using, but given this is not a remoted version
  // of POVWIN, we just call the test here.
  const OptimizedNoiseInfo* pNoise = GetRecommendedOptimizedNoise();
  selectedNoiseFunc = pNoise->name;
#endif // TRY_OPTIMIZED_NOISE

  load_tool_menu (ToolIniFileName) ;
  if (GetHKCU("FileQueue", "ReloadOnStartup", 0))
  {
    unsigned count = GetHKCU("FileQueue", "QueueCount", 0) ;
    for (unsigned n = 0 ; n < count && n < FileQueue::MaxFiles ; n++)
    {
      char name [_MAX_PATH] ;
      sprintf (str, "QueuedFile%u", n) ;
      if (GetHKCU("FileQueue", str, "", name, sizeof (name)) != 0)
        TheFileQueue.Add (name, false) ;
    }
    if (TheFileQueue.Count () != 0)
      message_printf ("Loaded %d entr%s into file queue\n", TheFileQueue.Count (), TheFileQueue.Count () == 1 ? "y" : "ies") ;
    update_queue_status (false) ;
  }

  buffer_message (mDivider, "\n") ;

  if (demo_mode)
  {
    message_printf ("Running demonstration\n") ;
    argc = 0 ;
    handle_main_command (CM_DEMO, 0) ;
  }

  if (benchmark_mode)
  {
    message_printf ("Running benchmark\n") ;
    argc = 0 ;
    handle_main_command (CM_BENCHMARK, 0) ;
  }

  SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;

  if (debugging)
  {
    message_printf ("My window handle is %p\n", main_window) ;

    if (HaveWin95OrLater ())
      message_printf ("Win95 or later detected\n") ;
    if (HaveWin98OrLater ())
      message_printf ("Win98 or later detected\n") ;
    if (HaveNT4OrLater ())
      message_printf ("WinNT or later detected\n") ;
    if (HaveWin2kOrLater ())
      message_printf ("Win2k or later detected\n") ;
    if (HaveWinXPOrLater ())
      message_printf ("WinXP or later detected\n") ;
    if (IsW95UserInterface)
      message_printf ("Windows 95 user interface flag is set\n") ;
  }

  // this comes before the files that were named on the command line, so that one of those is in front
  if (firstStart && (EditGetFlags() & EDIT_CAN_OPEN) != 0)
    EditShowBuiltinFile (CHANGESFILE) ;

  for (i = 0 ; i < EditFileCount ; i++)
  {
    if (EditGetFlags () & EDIT_CAN_OPEN)
      EditOpenFile (EditFiles [i]) ;
    free (EditFiles [i]) ;
    EditFiles [i] = NULL ;
  }
  EditFileCount = 0 ;

  if (firstStart)
    msgmodel_show_startup () ;                      // the start-up text, with the notices of the libraries, is shown open once
  ::EditQuietOpenErrors (false) ;

  // the editor's key set, if it has not been chosen yet: asked once, at an ordinary start only (a render from the command
  // line, /EXIT, the demo and the benchmark leave the question for the next one)
  if (!(argc > 1 || render_requested || exit_after_render || demo_mode || benchmark_mode))
    EditAskKeySet () ;

#if POV_RAY_HAS_UPDATE_CHECK
  DoUpdateCheck () ;
#endif

  msgmodel_startup_end () ;

  // automatically call the rendering engine if there were any parameters on the command line
  if (!rendering && (argc > 1 || render_requested))
  {
    if (render_requested)
    {
      wrapped_printf ("Requested render file is '%s'", requested_render_file) ;
      strcpy (source_file_name, requested_render_file) ;
    }
    if (argc > 1)
      wrapped_printf ("Calling rendering engine with parameters '%s'", command_line) ;
    // with /EXIT, a render that could not even be started (e.g. a bad command line) must still
    // end the program; `render_stopped`, which does so for all other renders, is never called then.
    if (!start_rendering (!render_requested) && exit_after_render)
      DestroyWindow (main_window) ;
  }

  // which folders are in use, how each was found, and what was taken over at this start (set_up_places)
  for (size_t note = 0 ; note < PlaceNotes.size () ; note++)
    message_printf ("%s\n", PlaceNotes [note].c_str ()) ;

#ifdef _DEBUG
  if (sizeof (ExternalVarStruct) != 0x9350)
    PovMessageBox ("Compatibility problem - ExternalVarStruct has changed size", "Warning") ;
#endif

  if (ListenMode)
    handle_main_command (CM_SHOWMAINWINDOW, 0) ;

  if (debugging)
    debug_output("Entering GetMessage loop\n") ;

  try
  {
    while (!exit_loop)
    {
      // since the render thread can really slow things down for the UI (this becomes
      // a problem if the user sets the render priority to high and then finds the
      // UI unresponsive when attempting to change it back), we only sleep here if
      // there's no events in the queue that we feel the need to handle immediately.
      // (if one of these messages turns up while we're sleeping we'll get woken).
      // N.B. longer wait times resulted in complaints from some testers, apparently
      // there's some machines out there that don't exit the wait for some types of
      // input.
      MsgWaitForMultipleObjects (0, NULL, FALSE, 10, QS_ALLINPUT) ;
  //  MsgWaitForMultipleObjects (0, NULL, FALSE, 10, QS_HOTKEY | QS_KEY | QS_MOUSEBUTTON) ;

      if (StartInsertRender)
      {
        if (!rendering)
          start_rendering (false) ;
        StartInsertRender = false ;
      }

      // The next file of the queue. It starts here and not in the timer, which runs on while a window waits for an answer:
      // nobody would notice the end of a render before that window is closed, for only this loop asks the renderer.
      // An unattended start renders what its command line names, not the queue that an earlier session has left.
      if (QueueDue)
      {
        QueueDue = false ;
        if (!rendering && !UnattendedStart () && TheFileQueue.Ready (auto_render != 0))
          render_from_queue () ;
      }

      if (quit != 0)
        if (quit + 15 < time (NULL))
          break ;

      ProcessSession();
      while (PeekMessage (&msg, NULL, 0, 0, PM_REMOVE))
      {
        if (msg.message == WM_QUIT)
        {
          exit_loop = true ;
          break ;
        }

        // we have to disable all these calls because HTML Help has a bug (on some
        // platforms - I can't work out the exact conditions that trigger it) which
        // will cause the cursor to flash between normal and the busy state (normally
        // an hourglass) several times a second, continually (even if help isn't open).
        // See job #124.
    #ifdef HTMLHELP_FIXED
        if (HtmlHelp (NULL, NULL, HH_PRETRANSLATEMESSAGE, (DWORD) &msg))
          continue ;
    #else
        // we need to pass on these messages, otherwise help navigation messages
        // will go to us instead of the help window
        if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN)
          if (!IsChild (main_window, msg.hwnd))
            if (HtmlHelp (NULL, NULL, HH_PRETRANSLATEMESSAGE, (DWORD_PTR) &msg))
              continue ;
    #endif
        // Peek at Render sees each key first: its key going up ends it, and while it shows the editor gets no keys
        int peek = UnderlayPeekFilter (&msg) ;
        if (peek == 1)
          continue ;
        // then the two windows that stay open beside this one, the file queue and the settings of the picture behind the text:
        // for Tab, the letters of their labels, ...
        if (FileQueueMessage (&msg) || UnderlayWindowMessage (&msg))
          continue ;
        if (!TranslateAccelerator (main_window, EditGetAccelerators (), &msg))
        {
          if (peek == 2)
            continue ;
          TranslateMessage (&msg) ;
          if (msg.hwnd == toolbar_cmdline)
          {
            if (msg.message == WM_CHAR)
              if (handle_toolbar_cmdline (msg.wParam, msg.lParam))
                continue ;
          }
          DispatchMessage (&msg) ;
        }
        ProcessSession();
      }
    }
  }
  catch(std::exception& e)
  {
    sprintf (str, "Caught exception: %s", e.what()) ;
    if (debugging)
      debug_output ("%s\n", str) ;
    MessageBox (NULL, str, "POV-Ray Critical Error", MB_ICONSTOP) ;
    std::exit(1);
  }

  if (debugging)
    debug_output ("Dropping out of message loop\n") ;

  try
  {
    DeleteFrontend();
#ifdef RTR_SUPPORT
    // normally done when the render ends; this catches an exit during a render. a reader
    // thread still inside the camera driver gets a few seconds to leave it, so that the
    // driver is not torn down in mid-call if that can be avoided.
    std::vector<std::string> captureReport ;
    StopVideoCapture (captureReport) ;
    WaitForVideoReaders (kExitReaderWaitMs) ;
    // notices that can no longer be shown: free them
    SetVideoNotifier (NULL) ;
    MSG noteMsg ;
    while (PeekMessage (&noteMsg, NULL, VIDEO_CAPTURE_NOTE_MESSAGE, VIDEO_CAPTURE_NOTE_MESSAGE, PM_REMOVE))
      free ((void *) noteMsg.lParam) ;
#endif
    cleanup_all () ;
  }
  catch(pov_base::Exception& e)
  {
    // don't do much about POV exceptions here: often, they will relate to the front end
    // not cleaning up fast enough (i.e. due to a lot of memory de-allocation)
    if (debugging)
      debug_output ("Caught exception: %s\n", e.what()) ;
  }
  catch(std::exception& e)
  {
    sprintf (str, "Caught exception: %s", e.what()) ;
    if (debugging)
      debug_output ("%s\n", str) ;
    MessageBox (NULL, str, "POV-Ray Critical Error", MB_ICONSTOP) ;
  }

  _fcloseall () ;
#ifndef _WIN64
  // win64 - get exception during HH_UNINITIALIZE
  HtmlHelp (NULL, NULL, HH_UNINITIALIZE, (DWORD) help_cookie) ;
#endif

  if (debugging)
    debug_output ("exiting WinMain()\n") ;
  // with /EXIT, let the caller tell a failed render from a successful one
  return (exit_after_render ? povray_return_code : 0) ;
}
