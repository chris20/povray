//******************************************************************************
///
/// @file windows/pvmsgmodel.h
///
/// What POV-Ray's messages mean for the message pane's structure: render
/// blocks, warning and error items, and where each line goes.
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

#ifndef PVMSGMODEL_H_INCLUDED
#define PVMSGMODEL_H_INCLUDED

#include <string>

#include "cmedit\msgpane.h"
#include "cmedit\msgsettings.h"

namespace povwin
{

typedef enum
{
  miWarning,
  miPossibleError,
  miError
} MessageItemType ;

typedef enum
{
  roCompleted,
  roFailed,
  roCancelled
} RenderOutcome ;

// The sections the front end prints as console text, each under a title line of its own (the titles are in
// pvmsgmodel.cpp). Each has its own open or closed state.
typedef enum
{
  msParserOptions,
  msAnimationOptions,
  msImageOutputOptions,
  msInformationOutputOptions,
  msParserStatistics,
  msParserTime,
  msRenderOptions,
  msRenderStatistics,
  msRenderTime,
  msCount
} MessageSection ;

// The kinds of block, kept with each header in the pane (MessagePaneLine::Tag) so that a click in the fold margin can
// be told apart by kind. A section's tag is mbSection plus its MessageSection.
typedef enum
{
  mbNone = 0,
  mbStartup,
  mbRender,
  mbWarningItem,
  mbPossibleErrorItem,
  mbErrorItem,
  mbFrame,
  mbSection
} MessageBlockKind ;

// The state new blocks of a kind start in: the defaults, then whatever the user last gave a block of the kind in the
// fold margin. Error items always start open; a render block is open while it runs and closed when the next one
// starts; an animation frame is open while it runs and closed when the next one starts unless it holds a warning or
// an error. The user's clicks change none of those.
struct MessageFoldDefaults
{
  bool        StartupBlock ;
  bool        WarningItem ;
  bool        PossibleErrorItem ;
  bool        Sections [msCount] ;
} ;

// Their values are settings ([Messages] Open<Kind> in pvedit.ini, read when the pane is set up). With
// MessageRememberStates (RememberStates) on, the user's clicks change them and they are written at once; with it off,
// they stay as the settings say.
extern MessageFoldDefaults MessageFoldStates ;
extern bool MessageRememberStates ;

const char *msgmodel_section_title (MessageSection section) ;   // as the front end prints it

void msgmodel_initialise (void) ;                   // once the pane exists: its handlers

// plain lines from the producers (pvtext.cpp), at the current level
void msgmodel_line (MessagePaneKind kind, const char *text, size_t length) ;
void msgmodel_open_line (MessagePaneKind kind, const char *text, size_t length) ;
void msgmodel_close_open_line (MessagePaneKind kind, const char *text, size_t length) ;
void msgmodel_replace_last_line (MessagePaneKind kind, const char *text, size_t length) ;
void msgmodel_from_session (bool on) ;             // ProcessSession's messages follow (on) or have ended

// a warning, possible error or error with its parts; file is as the front end gave it
void msgmodel_item (MessageItemType type, const std::string& message, const std::string& file, int line, int column) ;

void msgmodel_startup_begin (void) ;
void msgmodel_startup_end (void) ;
void msgmodel_show_startup (void) ;                 // before msgmodel_startup_end: this start shows the start-up block open
void msgmodel_render_begin (void) ;
void msgmodel_render_scene (const char *fileName, unsigned width, unsigned height) ;
void msgmodel_render_frame (int frame, int totalFrames) ;   // a frame of an animation starts
void msgmodel_render_end (RenderOutcome outcome, double seconds) ;

void msgmodel_clear (void) ;                        // empties the pane
void msgmodel_resume (void) ;                       // after a clear: a render in progress gets its block back
void msgmodel_set_max_lines (int lines) ;

// the producer of items (pvtext.cpp, beside buffer_stream_message): the GUI-extension hook gets the flattened line as
// before, the model the parts
void buffer_item_message (msgtype message_type, MessageItemType item_type, const std::string& message,
                          const std::string& file, int line, int column, bool divider) ;
// the start of an animation frame: the hook gets the divider it always got, the model the frame
void buffer_frame_message (int frame, int totalFrames) ;

}

#endif // PVMSGMODEL_H_INCLUDED
