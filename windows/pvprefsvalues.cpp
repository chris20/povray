//******************************************************************************
///
/// @file windows/pvprefsvalues.cpp
///
/// The values behind the controls of the Preferences: how each is read, set, put back to
/// its default, and whether it can be used now.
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
#include <htmlhelp.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvcommands.h"
#include "pvdialog.h"
#include "pvdisplay.h"
#include "pvedit.h"
#include "pvfilename.h"
#include "pvfolder.h"
#include "pvhdr.h"
#include "pvprefsvalues.h"
#include "pvqueue.h"
#include "pvunderlaygui.h"
#include "renderpos.h"
#include "cmedit/options.h"
#include "backend/povray.h"

#ifdef RTR_SUPPORT
  #include "rtrsupport.h"
#endif

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern HWND             main_window ;
extern bool             rendering ;
extern unsigned         drop_choice ;
extern unsigned         render_priority ;
extern unsigned         on_completion ;
extern int              io_restrictions ;
extern bool             AutoAppendPaths ;
extern bool             RenderwinIsChild ;
extern bool             render_complete_sound_enabled ;
extern bool             parse_error_sound_enabled ;
extern bool             render_error_sound_enabled ;
extern char             render_complete_sound [_MAX_PATH] ;
extern char             parse_error_sound [_MAX_PATH] ;
extern char             render_error_sound [_MAX_PATH] ;
extern char             ToolIniFileName [_MAX_PATH] ;

namespace
{

// The tick for the contrast stands for a number (UnderlaySettings::MinContrast): up to the first one nothing is protected,
// and the second is what the tick sets. Another one can only come from the file.
const int               ContrastOff = 10 ;
const int               ContrastOn = 30 ;

const char              NoCamera [] = "(no camera is connected)" ;
const char              NotConnected [] = " (not connected)" ;

// the sounds: the controls, the variables, the keys in [Sounds] and the files that come with the program
const struct
{
  int                   Tick ;
  int                   File ;
  int                   Browse ;
  bool                  *Enabled ;
  char                  *Name ;
  const char            *EnabledKey ;
  const char            *NameKey ;
  const char            *Default ;
}                       Sounds [] =
{
  { pcSoundDone, pcSoundDoneFile, pcSoundDoneBrowse, &render_complete_sound_enabled, render_complete_sound,
    "RenderCompleteSoundEnabled", "RenderCompleteSound", "sounds\\Render Finished.wav" },
  { pcSoundError, pcSoundErrorFile, pcSoundErrorBrowse, &parse_error_sound_enabled, parse_error_sound,
    "ParseErrorSoundEnabled", "ParseErrorSound", "sounds\\Parse Error.wav" },
  { pcSoundFailed, pcSoundFailedFile, pcSoundFailedBrowse, &render_error_sound_enabled, render_error_sound,
    "RenderErrorSoundEnabled", "RenderErrorSound", "sounds\\Render Cancelled.wav" },
} ;
const int               SoundCount = sizeof (Sounds) / sizeof (Sounds [0]) ;

void Send (int command)
{
  SendMessage (main_window, WM_COMMAND, command, 0) ;
}

// the row of the editor's table behind a control; -1: none
int EditorOption (const PrefRow &row)
{
  static std::map<int, int> known ;
  std::map<int, int>::const_iterator it = known.find (row.Id) ;

  if (it != known.end ())
    return (it->second) ;
  int index = row.Family == pfEditor && row.High > row.Low ? OptionIndex (row.Value) : -1 ;
  known [row.Id] = index ;
  return (index) ;
}

int MessageOption (const PrefRow &row)
{
  switch (row.Id)
  {
    case pcPaneWrap :      return (moWrap) ;
    case pcPaneIndent :    return (moIndent) ;
    case pcPaneWrapAt :    return (moWrapWidth) ;
    case pcPaneLines :     return (moMaxLines) ;
    case pcPaneRemember :  return (moRemember) ;
  }
  return (-1) ;
}

int ValueOf (int id)
{
  return (PrefValue (PrefRows [PrefRowOf (id)])) ;
}

// the choice whose command is this one
int ChoiceOf (const PrefRow &row, unsigned command)
{
  for (int i = 0 ; i < PrefMostChoices ; i++)
    if (row.Commands [i] != 0 && (unsigned) row.Commands [i] == command)
      return (i) ;
  return (0) ;
}

int PictureValue (const PrefRow &row, const UnderlaySettings &s)
{
  switch (row.Id)
  {
    case pcBehind :        return (s.Panes) ;
    case pcBehindSize :    return (s.Size) ;
    case pcBehindPlace :   return (s.Position) ;
    case pcStrength :      return (s.Strength) ;
    case pcContrast :      return (s.MinContrast > ContrastOff) ;
    case pcHoldBack :      return (s.Line) ;
    case pcFade :          return (s.LineFade) ;
    case pcHideRender :    return (s.HideRenderWindow != 0) ;
  }
  return (0) ;
}

void SetPictureValue (const PrefRow &row, UnderlaySettings &s, int value)
{
  switch (row.Id)
  {
    case pcBehind :        s.Panes = value ; break ;
    case pcBehindSize :    s.Size = value ; break ;
    case pcBehindPlace :   s.Position = value ; break ;
    case pcStrength :      s.Strength = value ; break ;
    case pcContrast :      s.MinContrast = value ? ContrastOn : ContrastOff ; break ;
    case pcHoldBack :      s.Line = value ; break ;
    case pcFade :          s.LineFade = value ; break ;
    case pcHideRender :    s.HideRenderWindow = value ; break ;
  }
}

void ApplyPicture (const UnderlaySettings &s, bool store)
{
  UnderlayApply (s, store) ;
  UnderlayWindowFill () ;                           // the small window with the same settings
}

#ifdef RTR_SUPPORT

// the cameras that are connected
const std::vector<std::string> &Cameras (bool ask)
{
  static std::vector<std::string> cameras ;
  static bool           known ;

  if (ask || !known)
  {
    cameras.clear () ;
    for (UINT id = CM_FIRSTVIDEOSOURCE ; id <= CM_LASTVIDEOSOURCE ; id++)
    {
      const char *name = get_video_source_name (id) ;
      if (name == NULL)
        break ;
      cameras.push_back (name) ;
    }
    known = true ;
  }
  return (cameras) ;
}

// The camera that is chosen: none by name is the first; and one that is not connected stands behind those that are.
int CameraValue (void)
{
  const std::vector<std::string> &cameras = Cameras (false) ;
  std::string chosen = GetVideoSourceName () ;

  for (size_t i = 0 ; i < cameras.size () ; i++)
    if (cameras [i] == chosen)
      return ((int) i) ;
  return (chosen.empty () ? 0 : (int) cameras.size ()) ;
}

#endif

// the value of a control for which a command or a function sets a variable of the program
int ProgramValue (const PrefRow &row)
{
  bool now, first ;

  if (row.Family == pfToggle && toggle_state (row.Commands [0], &now, &first))
    return (now) ;
  for (const auto &sound : Sounds)
    if (row.Id == sound.Tick)
      return (*sound.Enabled) ;
  switch (row.Id)
  {
    case pcDropped :       return (drop_choice == dcRenderAtOnce ? 1 : drop_choice == dcIntoQueue ? 2 : 0) ;
    case pcPriority :      return (ChoiceOf (row, render_priority)) ;
    case pcThreads :       return ((int) ThreadCount) ;
    case pcTray :          return (GetHKCU ("MainWindow", "MinimizeToTray", 0) != 0) ;
    case pcBackupCopies :  return (std::max (0, std::min ((int) GetHKCU ("General", "SettingsBackups", OptionsBackupsDefault ()), row.High))) ;
    case pcReloadQueue :   return (GetHKCU ("FileQueue", "ReloadOnStartup", 0) != 0) ;
    case pcWhenDone :      return (ChoiceOf (row, on_completion)) ;
    case pcPlace :         return (RenderwinPlacement) ;
    case pcSide :          return (RenderwinSide) ;
    case pcGap :           return (RenderwinGap) ;
    case pcShift :         return (RenderwinShift) ;
    case pcFollow :        return (RenderwinFollow) ;
    case pcHdr :           return (RenderwinHdr == HdrOff) ;
    case pcHdrLimit :      return (RenderwinHdrLimit == 8 ? 1 : RenderwinHdrLimit == 4 ? 2 : RenderwinHdrLimit == 2 ? 3 : 0) ;
    case pcDrag :          return (RenderwinDragSelects) ;
    case pcOwnInclude :    return (AutoAppendPaths) ;
    case pcRestrictions :  return (io_restrictions) ;
    case pcToolsPrint :    return (GetHKCU ("General", "PrintToolCommands", 0) != 0 || GetHKCU ("General", "Debug", 0) != 0) ;
#ifdef RTR_SUPPORT
    case pcCameraAllowed : return (GetVideoCaptureAllowed ()) ;
    case pcCamera :        return (CameraValue ()) ;
#endif
  }
  return (0) ;
}

// what no command does
void ApplyProgram (const PrefRow &row, int value)
{
  for (const auto &sound : Sounds)
    if (row.Id == sound.Tick)
    {
      *sound.Enabled = value != 0 ;
      PutHKCU ("Sounds", sound.EnabledKey, (unsigned) value) ;
      return ;
    }
  switch (row.Id)
  {
    case pcThreads :
         // (0 in the file is one for each processor, on whatever computer it is read)
         ThreadCount = value ;
         PutHKCU ("Renderer", "Threads", ThreadCount == NumberOfCPUs ? 0 : ThreadCount) ;
         break ;

    case pcTray :
         PutHKCU ("MainWindow", "MinimizeToTray", (unsigned) value) ;
         break ;

    case pcBackupCopies :
         PutHKCU ("General", "SettingsBackups", (unsigned) value) ;
         break ;

    case pcReloadQueue :
         PutHKCU ("FileQueue", "ReloadOnStartup", (unsigned) value) ;
         FileQueueChanged () ;
         break ;

    // (as text, since PutHKCU writes numbers without a sign)
    case pcGap :
         RenderwinGap = value ;
         PutHKCU ("RenderWindow", "PlacementGap", std::to_string (value)) ;
         break ;

    case pcShift :
         RenderwinShift = value ;
         PutHKCU ("RenderWindow", "PlacementShift", std::to_string (value)) ;
         break ;

    // (read each time that a tool is chosen)
    case pcToolsPrint :
         PutHKCU ("General", "PrintToolCommands", (unsigned) value) ;
         break ;

    case pcOwnInclude :
         AutoAppendPaths = value != 0 ;
         PutHKCU ("General", "AutoAppendPaths", (unsigned) value) ;
         break ;

#ifdef RTR_SUPPORT
    case pcCamera :
         if (value < (int) Cameras (false).size ())
           Send (CM_FIRSTVIDEOSOURCE + value) ;
         break ;
#endif
  }
}

void SetSoundFile (int i, const std::string &name)
{
  strncpy (Sounds [i].Name, name.c_str (), _MAX_PATH - 1) ;
  Sounds [i].Name [_MAX_PATH - 1] = '\0' ;
  PutHKCU ("Sounds", Sounds [i].NameKey, Sounds [i].Name) ;
}

// the notices that the user has switched off: each has a key in [DontShowAgain], which is not 0 then
std::vector<std::string> NoticesOff (void)
{
  std::vector<char>     names (8192) ;              // one behind the other
  std::vector<std::string> off ;

  GetHKCU ("DontShowAgain", NULL, "", &names [0], (unsigned) names.size ()) ;
  for (const char *name = &names [0] ; *name != '\0' ; name += strlen (name) + 1)
    if (GetDontShowAgain (name))
      off.push_back (name) ;
  return (off) ;
}

void ShowNoticesAgain (void)
{
  std::vector<std::string> off = NoticesOff () ;
  std::string which = off.size () == 1 ? "Show the notice again that you have switched off?" :
                                         "Show the " + std::to_string (off.size ()) + " notices again that you have switched off?" ;

  if (off.empty () || !PreferencesQuestion (which, "Preferences"))
    return ;
  for (const std::string &name : off)
    PutHKCU ("DontShowAgain", name.c_str (), (const char *) NULL) ;     // (takes the key out)
  status_printf (StatusMessage, off.size () == 1 ? "The notice is shown again." : "The notices are shown again.") ;
}

std::string DefaultSoundFile (int i)
{
  return (std::string (BinariesPath) + Sounds [i].Default) ;
}

}
// end of the anonymous namespace

void PrefBeforeReading (void)
{
  OptionsFromEditor () ;
}

int PrefValue (const PrefRow &Row)
{
  int value ;

  if (EditorOption (Row) >= 0)
    value = OptionValue (EditorOption (Row)) ;
  else if (Row.Family == pfMessages)
    value = MessageOptionValue (MessageOption (Row)) ;
  else if (Row.Family == pfPicture)
    value = PictureValue (Row, UnderlayCurrent ()) ;
  else
    value = ProgramValue (Row) ;
  return ((Row.Flags & prInverted) != 0 ? !value : value) ;
}

bool PrefApply (const PrefRow &Row, int Value)
{
  UnderlaySettings s ;

  // (the choices of the camera are not in the table)
  if (Row.Id != pcCamera && (Value < Row.Low || Value > Row.High))
    return (false) ;
  if (Value == PrefValue (Row))
    return (true) ;
  if ((Row.Flags & prInverted) != 0)
    Value = !Value ;
  if (EditorOption (Row) >= 0)
    return (OptionApply (EditorOption (Row), Value)) ;
  switch (Row.Family)
  {
    case pfMessages :
         return (MessageOptionApply (MessageOption (Row), Value)) ;

    case pfPicture :
         s = UnderlayCurrent () ;
         SetPictureValue (Row, s, Value) ;
         ApplyPicture (s, true) ;
         return (true) ;

    case pfToggle :
         Send (Row.Commands [0]) ;                  // (it is not what it is to be: the command turns it round)
         return (true) ;

    case pfCommand :
         Send (Row.Commands [Value]) ;
         return (true) ;

    case pfProgram :
         ApplyProgram (Row, Value) ;
         return (true) ;

    default :
         return (false) ;
  }
}

int PrefDefault (const PrefRow &Row)
{
  bool now, first ;
  int value = 0 ;

  if (EditorOption (Row) >= 0)
    value = OptionDefault (EditorOption (Row)) ;
  else if (Row.Family == pfMessages)
    value = MessageOptionDefault (MessageOption (Row)) ;
  else if (Row.Family == pfPicture)
    value = PictureValue (Row, UnderlayDefaults ()) ;
  else if (Row.Family == pfToggle && toggle_state (Row.Commands [0], &now, &first))
    value = first ;
  else
    switch (Row.Id)
    {
      // as read_INI_settings (pvmisc.cpp) has a key that is not in the file; for those not named here that is the first
      // choice, 0 or off
      case pcPriority :      value = ChoiceOf (Row, CM_RENDERPRIORITY_NORMAL) ; break ;
      case pcThreads :       value = NumberOfCPUs < 1 ? 1 : NumberOfCPUs > 255 ? 255 : (int) NumberOfCPUs ; break ;
      case pcBackupCopies :  value = OptionsBackupsDefault () ; break ;
      case pcOwnInclude :
      case pcSoundDone :
      case pcSoundError :
      case pcSoundFailed :
      case pcRestrictions :  value = 1 ; break ;
    }
  return ((Row.Flags & prInverted) != 0 ? !value : value) ;
}

void PrefStrengthDragged (int Value)
{
  UnderlaySettings s = UnderlayCurrent () ;

  s.Strength = Value ;
  ApplyPicture (s, false) ;
}

void PrefStrengthDone (int Value)
{
  UnderlaySettings s = UnderlayCurrent () ;

  s.Strength = Value ;
  ApplyPicture (s, true) ;
}

bool PrefShown (const PrefRow &Row)
{
#if POV_RAY_HAS_UPDATE_CHECK
  if ((Row.Flags & prNoUpdates) != 0)
    return (false) ;
#endif
#ifndef RTR_SUPPORT
  if (Row.Id == pcCameraAllowed || Row.Id == pcCamera)
    return (false) ;
#endif
  return (true) ;
}

bool PrefEnabled (const PrefRow &Row)
{
  switch (Row.Id)
  {
    case pcUpdates :
    case pcSendInfo :
         return (POV_RAY_HAS_UPDATE_CHECK != 0) ;

    case pcNotices :
         return (!NoticesOff ().empty ()) ;

    // the file appears when the first macro is saved
    case pcFileMacros :
         return (GetFileAttributes (OptionsFile (ofMacros).c_str ()) != INVALID_FILE_ATTRIBUTES) ;

    // the caret is kept in the text, or it may stand behind the end of a line: never both
    case pcBeyondEnd :
         return (ValueOf (pcConstrain) == 0) ;

    case pcClearHistory :
         return (OptionsHaveHistory ()) ;

    // ([General] Debug, which can only be set in the file, prints them too)
    case pcToolsPrint :
         return (GetHKCU ("General", "Debug", 0) == 0) ;

    // a render has these when it starts
    case pcPicture :
    case pcThreads :
         return (!rendering) ;

    // (Windows hides a window that is kept in front with the main window, whatever is set)
    case pcHideIt :
         return (!RenderwinIsChild) ;

    case pcHdrLimit :
         return (RenderwinHdr != HdrOff) ;

    // the side and the distance only count where the window is put beside the main window
    case pcSide :
    case pcGap :
    case pcShift :
         return (RenderwinPlacement != rpWhereLeft) ;

    // The picture behind the text, as in its own window: while it is off, only that can be changed; and nothing while Windows
    // shows high contrast, where there is no picture.
    case pcBehind :
         return (!UnderlayHighContrast ()) ;

    case pcBehindSize :
    case pcBehindPlace :
    case pcStrength :
    case pcContrast :
    case pcHoldBack :
    case pcFade :
    case pcHideRender :
         return (!UnderlayHighContrast () && UnderlayCurrent ().Panes != upOff) ;

    case pcPaneEditorFont :
         return (MessageFontIsOwn ()) ;

    // the column means nothing while long lines do not wrap
    case pcPaneWrapAt :
         return (MessageOptionValue (moWrap) != 0) ;

#ifdef RTR_SUPPORT
    case pcCamera :
         return (GetVideoCaptureAllowed () && !Cameras (false).empty ()) ;
#endif
  }
  return (true) ;
}

std::string PrefText (const PrefRow &Row)
{
  for (const auto &sound : Sounds)
    if (Row.Id == sound.File)
      return (sound.Name) ;
  switch (Row.Id)
  {
    case pcSettingsFolder :  return (SettingsPath) ;
    case pcFontText :        return (OptionsFontText ()) ;
    case pcOpenFrom :        return (OptionsInitialDir ()) ;
    case pcMargins :         return (OptionsMarginsText ()) ;
    case pcPaneFontText :    return (MessageFontText ()) ;
  }
  return ("") ;
}

std::vector<std::string> PrefChoices (const PrefRow &Row, bool Ask)
{
  std::vector<std::string> choices ;

#ifdef RTR_SUPPORT
  if (Row.Id == pcCamera)
  {
    choices = Cameras (Ask) ;
    if (CameraValue () == (int) choices.size () && !GetVideoSourceName ().empty ())
      choices.push_back (GetVideoSourceName () + NotConnected) ;
    if (choices.empty ())
      choices.push_back (NoCamera) ;
  }
#endif
  return (choices) ;
}

// A file with colors for the editor: its name, or an empty text if none is chosen. The window starts in the folder with the settings.
static std::string ChooseColorFile (HWND Owner, bool Save, const char *Title)
{
  char                  name [_MAX_PATH] = "" ;
  OPENFILENAMEA         choice ;

  if (Save)
    strcpy (name, "My colors.ini") ;
  memset (&choice, 0, sizeof (choice)) ;
  choice.lStructSize = sizeof (choice) ;
  choice.hwndOwner = Owner ;
  choice.lpstrFilter = "Files with colors (*.ini)\0*.ini\0All files (*.*)\0*.*\0" ;
  choice.lpstrFile = name ;
  choice.nMaxFile = sizeof (name) ;
  choice.lpstrInitialDir = SettingsPath ;
  choice.lpstrTitle = Title ;
  choice.lpstrDefExt = "ini" ;
  choice.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (Save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST) ;
  return ((Save ? ChooseSaveName (&choice) : ChooseOpenName (&choice)) ? name : "") ;
}

static void ColorsAndFiles (HWND Owner, bool Save)
{
  const char            *title = Save ? "Save Colors" : "Load Colors" ;
  std::string           name ;
  std::string           why ;

  if (PreferencesAsk ([&] { name = ChooseColorFile (Owner, Save, title) ; return (1) ; }) == 0 || name.empty ())
    return ;
  if (Save)
    why = OptionsSaveColours (name) ;
  else
    why = OptionsLoadColours (name, [&]
    {
      return (PreferencesQuestion ("The colors of the file take the place of those that you have now. If you want to keep those, save them first.\n\nReplace them?", title)) ;
    }) ;
  if (!why.empty ())
    PreferencesAsk ([&] { return (MessageBox (Owner, why.c_str (), title, MB_OK | MB_ICONEXCLAMATION)) ; }) ;
}

std::string PrefPress (const PrefRow &Row, HWND Owner)
{
  std::string chosen ;

  for (int i = 0 ; i < SoundCount ; i++)
    if (Row.Id == Sounds [i].Browse)
    {
      PreferencesAsk ([&]
      {
        const char *name = SelectSound (Owner, Sounds [i].Name) ;
        chosen = name != NULL ? name : "" ;
        return (0) ;
      }) ;
      if (!chosen.empty ())
        SetSoundFile (i, chosen) ;
      return ("") ;
    }
  switch (Row.Id)
  {
    case pcNotices :
         ShowNoticesAgain () ;
         break ;

    case pcOpenFolder :
         OpenFolder (Owner, SettingsPath) ;
         break ;

    case pcFileProgram :
         return (EngineIniFileName) ;

    case pcFileEditor :
         return (OptionsFile (ofEditor)) ;

    case pcFileKeys :
         return (OptionsFile (ofKeys)) ;

    case pcFileMacros :
         return (OptionsFile (ofMacros)) ;

    case pcToolList :
         return (ToolIniFileName) ;

    case pcClearHistory :
         if (PreferencesQuestion ("Clear the lists of texts searched for and replaced with?\n\nThis cannot be undone.", "Preferences"))
           OptionsClearHistory () ;
         break ;

    case pcFont :
         PreferencesAsk ([&] { OptionsChooseFont (Owner) ; return (0) ; }) ;
         break ;

    case pcBlackOnWhite :
    case pcWhiteOnBlack :
         OptionsSetScheme (Row.Id == pcWhiteOnBlack) ;
         break ;

    case pcColorsLoad :
    case pcColorsSave :
         ColorsAndFiles (Owner, Row.Id == pcColorsSave) ;
         break ;

    case pcOpenFromBrowse :
         PreferencesAsk ([&]
         {
           chosen = ChooseFolder (Owner, L"Folder the Open Window Starts In", OptionsInitialDir ()) ;
           return (0) ;
         }) ;
         if (!chosen.empty ())
           OptionsSetInitialDir (chosen) ;
         break ;

    case pcPageSetup :
         PreferencesAsk ([&] { OptionsPageSetup (Owner) ; return (0) ; }) ;
         break ;

    case pcPicture :
         // (its window belongs to the main window, and can end with a render)
         PostMessage (main_window, WM_COMMAND, CM_COMMANDLINE, 0) ;
         break ;

    case pcPaneFont :
         PreferencesAsk ([&] { MessageChooseFont (Owner) ; return (0) ; }) ;
         break ;

    case pcPaneEditorFont :
         MessageUseEditorFont () ;
         break ;
  }
  return ("") ;
}

bool PrefCanRestore (int Page)
{
  if (Page == ppKeyboard || Page == ppColors)
    return (true) ;
  for (int i = PrefFirstRow (Page) ; i < PrefFirstRow (Page + 1) ; i++)
    if (PrefRows [i].High > PrefRows [i].Low)
      return (true) ;
  return (false) ;
}

// Whether a setting is put back with the others of its page. Two of those that can be gray have a value all the same, which counts later: the
// number of threads for the next render, and whether the render window goes with the main window once it is no longer kept in front.
static bool IsPutBack (const PrefRow &Row)
{
  return (Row.High > Row.Low && (PrefEnabled (Row) || Row.Id == pcThreads || Row.Id == pcHideIt)) ;
}

void PrefRestore (int Page)
{
  // (twice, since one setting can turn another off: the caret behind the end of a line)
  for (int pass = 0 ; pass < 2 && Page != ppUnderlay ; pass++)
    for (int i = PrefFirstRow (Page) ; i < PrefFirstRow (Page + 1) ; i++)
      if (IsPutBack (PrefRows [i]))
        PrefApply (PrefRows [i], PrefDefault (PrefRows [i])) ;
  switch (Page)
  {
    case ppKeyboard :
         OptionsRestoreKeys () ;
         break ;

    case ppColors :
         OptionsRestoreLook () ;
         break ;

    case ppSaving :
         OptionsSetInitialDir ("") ;
         break ;

    case ppPrinting :
         OptionsRestoreMargins () ;
         break ;

    case ppRenderEnd :
         for (int i = 0 ; i < SoundCount ; i++)      // (also if the settings name a file that is not there, and this one is used for it)
           SetSoundFile (i, DefaultSoundFile (i)) ;
         break ;

    case ppUnderlay :
         ApplyPicture (UnderlayDefaults (), true) ;
         break ;

    case ppMessages :
         MessageRestoreDefaults () ;
         break ;
  }
}

}
