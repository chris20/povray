//******************************************************************************
///
/// @file windows/cmedit/msgsettings.h
///
/// The message pane's settings: section [Messages] of the editor's settings
/// file, the colours the pane takes from the editor's colour scheme, and the
/// open or closed state each kind of block starts in.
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

#ifndef MSGSETTINGS_H_INCLUDED
#define MSGSETTINGS_H_INCLUDED

#include <windows.h>

#include <string>

#include "msgpane.h"

// Plain functions with C++ linkage, like msgpane.h, that use nothing of the editor but the profile API, so that the
// host can include this and a test of the pane can link it. The keys of [Messages]:
//
//   Font, FontSize        the pane's font and its size in points (decimals allowed); absent: the editor's
//   Wrap                  1: long lines wrap at the window's width
//   WrapWidth             with Wrap: they wrap at this column, 1 to 1000, if the window is wider; 0: at its edge
//   Indent                spaces per level, 0 to 8
//   Colour<Kind>          #RRGGBB; absent: from the editor's colour scheme. Kinds: Normal, Warning, Error, Debug,
//                         Divider
//   Weight<Kind>          100 to 900; absent: the font's own
//   HeaderWeight          of header lines, 100 to 900
//   HeaderColour          of header lines, #RRGGBB; absent: their kind's
//   Colour<Part>          of a part of a line's text (MessagePanePart, msgpane.h), #RRGGBB; absent: worked out from
//                         the background and the colours above (MessagePartColours). Parts: Value, On, Off, Quiet,
//                         Leader, Title, Good, Caution, Bad
//   MaxLines              the lines of history kept, 1000 to 5000000
//   RememberStates        1: a block the user opens or closes sets the state new blocks of its kind start in
//   Open<Block>           1: blocks of that kind start open (the host names the kinds: MessageBlockSwitch)
//   OldFontRead           1: the old message window's font has been looked at (it is carried over once)
//   Zoom                  the pane's zoom, -10 to 60 (points added to the font size), kept apart from the editors'
//
// A value that is not understood counts as absent.

struct MessageSettings
{
  std::string FontName ;                            // empty: the editor's
  int         FontSizeCenti ;                       // hundredths of a point; 0: the editor's
  bool        Wrap ;
  int         WrapWidth ;                           // columns; 0: no limit
  int         Indent ;
  bool        ColourSet [mpkCount] ;                // false: the scheme's colour
  COLORREF    Colours [mpkCount] ;
  int         Weights [mpkCount] ;                  // 0: the font's own
  int         HeaderWeight ;
  bool        HeaderColourSet ;                     // false: the kind's colour
  COLORREF    HeaderColour ;
  bool        PartSet [mppCount] ;                  // false: the part's own default (MessagePartColours); that of
  COLORREF    Parts [mppCount] ;                    //   mppPlain is not used
  int         MaxLines ;
  bool        RememberStates ;
  int         Zoom ;
} ;

// One kind of block whose open or closed state is a setting, as the host describes it: the key is "Open" + Key, the
// label and the group are what the page Messages shows. Value is the host's own (the state new blocks start in).
struct MessageBlockSwitch
{
  const char  *Key ;
  const char  *Label ;
  const char  *Group ;                              // switches of one group are shown together; NULL: no group
  bool        *Value ;
  bool        Default ;
} ;

// what the host gives the editor's side once the pane exists
struct MessageHost
{
  const MessageBlockSwitch  *Blocks ;
  int                       BlockCount ;
  bool                      *Remember ;             // the host's copy of RememberStates
  void                      (*Apply) (void) ;       // the settings (or the editor's scheme or font) changed: apply them
} ;

const int   MessageWeightDefault = 0 ;              // "the font's own" in Weights
const int   MessageHeaderWeightDefault = MessagePaneDefaultHeaderWeight ;

const char *MessageKindName (int Kind) ;            // "Normal", "Warning", "Error", "Debug", "Divider"
// "Value", "On", "Off", "Quiet", "Leader", "Title", "Good", "Caution", "Bad"; "" for mppPlain and for no part
const char *MessagePartName (int Part) ;
void MessageSettingsDefaults (MessageSettings *Settings) ;
void MessageSettingsRead (const char *IniFile, MessageSettings *Settings) ;
// every key as Settings has it: values that mean "absent" (the editor's font, a scheme colour, the font's weight)
// remove their key; a key whose value is unchanged is not written again. Returns false if a write failed.
bool MessageSettingsWrite (const char *IniFile, const MessageSettings *Settings) ;
bool MessageZoomWrite (const char *IniFile, int Zoom) ;   // [Messages] Zoom alone, unless it is that already
// the switches' values from the file (absent: their defaults), and back
void MessageBlocksRead (const char *IniFile, const MessageBlockSwitch *Blocks, int Count) ;
bool MessageBlocksWrite (const char *IniFile, const MessageBlockSwitch *Blocks, int Count) ;
bool MessageOldFontRead (const char *IniFile) ;
void MessageSetOldFontRead (const char *IniFile) ;

// The colours of the kinds from an editor colour scheme: its background, its text and its directive colour.
// Normal text is the scheme's text, debug output its directive colour, warnings amber and errors red, each made dark
// enough on a light background and light enough on a dark one to read (a contrast of at least 4.5 to 1); the
// divider's rule is the text colour (the pane blends it with the background).
void MessageSchemeColours (COLORREF Background, COLORREF Text, COLORREF Directive, COLORREF Colours [mpkCount]) ;
double MessageContrast (COLORREF a, COLORREF b) ;   // the WCAG contrast ratio, 1 to 21

// The colours of the parts of a line's text on a background, from the colours of the kinds as the pane shows them
// (Kinds: the scheme's, or the user's own). A value is blue, a switch that is on and a good outcome green, a title
// purple: a darker shade of each on a light background and a lighter one on a dark background. Quiet text and a
// switch that is off are the normal text's colour moved towards the background. Each of these is made to read
// against the background as the kinds' colours are (a contrast of at least 4.5 to 1), which on a background that
// leaves little room brings them close to each other. The leader, which is there to lead the eye and not to be
// read, is nearer the background still and is not made to read. A caution is the colour of warnings and what is bad
// that of errors. Parts [mppPlain] is the normal text's colour.
void MessagePartColours (COLORREF Background, const COLORREF Kinds [mpkCount], COLORREF Parts [mppCount]) ;

// the pane's style from the settings, the editor's font and the scheme colours (Background and Scheme as above);
// FontStorage keeps the font name the style points to. The parts' colours are MessagePartColours' for the kinds'
// colours of the style; a title is in the colour of header lines if the user chose one; and a part the user gave a
// colour of its own has that.
void MessageSettingsToStyle (const MessageSettings *Settings, const char *EditorFont, int EditorSizeCenti, int EditorWeight,
                             COLORREF Background, const COLORREF Scheme [mpkCount], MessagePaneStyle *Style,
                             std::string *FontStorage) ;

#endif // MSGSETTINGS_H_INCLUDED
