//******************************************************************************
///
/// @file windows/cmedit/msgsettings.cpp
///
/// The message pane's settings in section [Messages] of the editor's
/// settings file (msgsettings.h lists the keys), the colours the pane takes
/// from the editor's colour scheme, and the pane's style made from both.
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

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "msgsettings.h"

extern "C" void SettingsFileBackup (const char *File) ;   // cmedit/settings.cpp: the daily backup
extern "C" void SettingsFileCreateWithHeader (const char *File) ;   // and pvedit.ini's header, if the file is new

namespace
{

const char              Section [] = "Messages" ;
const char              *KindNames [mpkCount] = { "Normal", "Warning", "Error", "Debug", "Divider" } ;
// the parts in the order of MessagePanePart; plain text has no name and no key
const char              *PartNames [mppCount] = { "", "Value", "On", "Off", "Quiet", "Leader", "Title", "Good", "Caution", "Bad" } ;
const double            MinContrast = 4.5 ;
// how far from the background towards the normal text quiet text and the leader are, in percent
const int               QuietPercent = 55 ;
const int               LeaderPercent = 30 ;

std::string ReadValue (const char *file, const char *key)
{
  char        str [512] ;

  GetPrivateProfileStringA (Section, key, "", str, sizeof (str), file) ;
  std::string s = str ;
  size_t first = s.find_first_not_of (" \t") ;
  if (first == std::string::npos)
    return ("") ;
  return (s.substr (first, s.find_last_not_of (" \t") - first + 1)) ;
}

bool HasValue (const char *file, const char *key)
{
  char        str [8] ;

  // a key that is there with an empty value is told apart from one that is not by the default given
  GetPrivateProfileStringA (Section, key, "\x01", str, sizeof (str), file) ;
  return (strcmp (str, "\x01") != 0) ;
}

// a whole number from low to high, or defval
int ReadNumber (const char *file, const char *key, int low, int high, int defval)
{
  std::string s = ReadValue (file, key) ;

  if (s.empty () || s.size () > 9 || s.find_first_not_of ("0123456789") != std::string::npos)
    return (defval) ;
  int val = atoi (s.c_str ()) ;
  return (val < low || val > high ? defval : val) ;
}

// as ReadNumber, a minus sign allowed
int ReadSigned (const char *file, const char *key, int low, int high, int defval)
{
  std::string s = ReadValue (file, key) ;
  bool        minus = !s.empty () && s [0] == '-' ;
  std::string digits = minus ? s.substr (1) : s ;

  if (digits.empty () || digits.size () > 9 || digits.find_first_not_of ("0123456789") != std::string::npos)
    return (defval) ;
  int val = minus ? -atoi (digits.c_str ()) : atoi (digits.c_str ()) ;
  return (val < low || val > high ? defval : val) ;
}

bool ReadColour (const char *file, const char *key, COLORREF *colour)
{
  std::string s = ReadValue (file, key) ;

  if (s.size () != 7 || s [0] != '#' || s.find_first_not_of ("0123456789abcdefABCDEF", 1) != std::string::npos)
    return (false) ;
  unsigned long val = strtoul (s.c_str () + 1, NULL, 16) ;
  *colour = RGB ((val >> 16) & 0xff, (val >> 8) & 0xff, val & 0xff) ;
  return (true) ;
}

// "8.25" -> 825; 0 for anything else, or a size outside 1 to 72 points
int ReadSize (const char *file, const char *key)
{
  std::string s = ReadValue (file, key) ;
  size_t      dot = s.find ('.') ;

  if (s.empty () || s.size () > 8 || s.find_first_not_of ("0123456789.") != std::string::npos ||
      (dot != std::string::npos && (s.find ('.', dot + 1) != std::string::npos || dot == 0 || dot + 1 == s.size ())))
    return (0) ;
  int centi = (int) floor (atof (s.c_str ()) * 100 + 0.5) ;
  return (centi < 100 || centi > 7200 ? 0 : centi) ;
}

std::string SizeText (int centi)
{
  char        str [32] ;

  if (centi % 100 == 0)
    sprintf (str, "%d", centi / 100) ;
  else if (centi % 10 == 0)
    sprintf (str, "%d.%d", centi / 100, centi % 100 / 10) ;
  else
    sprintf (str, "%d.%02d", centi / 100, centi % 100) ;
  return (str) ;
}

std::string ColourText (COLORREF c)
{
  char        str [16] ;

  sprintf (str, "#%02X%02X%02X", GetRValue (c), GetGValue (c), GetBValue (c)) ;
  return (str) ;
}

// the value written, unless it is there already; NULL removes the key. Returns false if a write failed. The day's
// backup of the file comes first (cmedit/settings.cpp).
bool Put (const char *file, const char *key, const char *value)
{
  if (value == NULL)
  {
    if (!HasValue (file, key))
      return (true) ;
    SettingsFileBackup (file) ;
    return (WritePrivateProfileStringA (Section, key, NULL, file) != 0) ;
  }
  if (HasValue (file, key) && ReadValue (file, key) == value)
    return (true) ;
  SettingsFileBackup (file) ;
  SettingsFileCreateWithHeader (file) ;
  return (WritePrivateProfileStringA (Section, key, value, file) != 0) ;
}

bool PutNumber (const char *file, const char *key, int value)
{
  char        str [16] ;

  sprintf (str, "%d", value) ;
  return (Put (file, key, str)) ;
}

double Channel (int v)
{
  double c = v / 255.0 ;
  return (c <= 0.04045 ? c / 12.92 : pow ((c + 0.055) / 1.055, 2.4)) ;
}

double Luminance (COLORREF c)
{
  return (0.2126 * Channel (GetRValue (c)) + 0.7152 * Channel (GetGValue (c)) + 0.0722 * Channel (GetBValue (c))) ;
}

bool DarkBackground (COLORREF back)
{
  return (MessageContrast (back, RGB (255, 255, 255)) > MessageContrast (back, RGB (0, 0, 0))) ;
}

// from, moved percent of the way to to
COLORREF Blend (COLORREF from, COLORREF to, int percent)
{
  return (RGB (GetRValue (from) + (GetRValue (to) - GetRValue (from)) * percent / 100,
               GetGValue (from) + (GetGValue (to) - GetGValue (from)) * percent / 100,
               GetBValue (from) + (GetBValue (to) - GetBValue (from)) * percent / 100)) ;
}

// c, moved towards white on a dark background or black on a light one in steps until it reads against back
COLORREF Readable (COLORREF c, COLORREF back)
{
  COLORREF    to = DarkBackground (back) ? RGB (255, 255, 255) : RGB (0, 0, 0) ;
  COLORREF    from = c ;

  for (int percent = 10 ; MessageContrast (c, back) < MinContrast && percent <= 100 ; percent += 10)
    c = Blend (from, to, percent) ;
  return (c) ;
}

}

//------------------------------------------------------------------------------------------------------------------------

const char *MessageKindName (int kind)
{
  return (kind >= 0 && kind < mpkCount ? KindNames [kind] : "") ;
}

const char *MessagePartName (int part)
{
  return (part >= 0 && part < mppCount ? PartNames [part] : "") ;
}

void MessageSettingsDefaults (MessageSettings *s)
{
  s->FontName.clear () ;
  s->FontSizeCenti = 0 ;
  s->Wrap = true ;
  s->WrapWidth = 0 ;
  s->Indent = MessagePaneDefaultIndent ;
  for (int k = 0 ; k < mpkCount ; k++)
  {
    s->ColourSet [k] = false ;
    s->Colours [k] = RGB (0, 0, 0) ;
    s->Weights [k] = MessageWeightDefault ;
  }
  s->HeaderWeight = MessageHeaderWeightDefault ;
  s->HeaderColourSet = false ;
  s->HeaderColour = RGB (0, 0, 0) ;
  for (int p = 0 ; p < mppCount ; p++)
  {
    s->PartSet [p] = false ;
    s->Parts [p] = RGB (0, 0, 0) ;
  }
  s->MaxLines = MessagePaneDefaultMaxLines ;
  s->RememberStates = true ;
  s->Zoom = 0 ;
}

void MessageSettingsRead (const char *file, MessageSettings *s)
{
  MessageSettingsDefaults (s) ;
  if (file == NULL)
    return ;
  s->FontName = ReadValue (file, "Font") ;
  s->FontSizeCenti = ReadSize (file, "FontSize") ;
  s->Wrap = ReadNumber (file, "Wrap", 0, 1, 1) != 0 ;
  s->WrapWidth = ReadNumber (file, "WrapWidth", 0, MessagePaneMaxWrapWidth, 0) ;
  s->Indent = ReadNumber (file, "Indent", 0, MessagePaneMaxIndent, MessagePaneDefaultIndent) ;
  for (int k = 0 ; k < mpkCount ; k++)
  {
    std::string name = KindNames [k] ;
    s->ColourSet [k] = ReadColour (file, ("Colour" + name).c_str (), &s->Colours [k]) ;
    s->Weights [k] = ReadNumber (file, ("Weight" + name).c_str (), 100, 900, MessageWeightDefault) ;
  }
  s->HeaderWeight = ReadNumber (file, "HeaderWeight", 100, 900, MessageHeaderWeightDefault) ;
  s->HeaderColourSet = ReadColour (file, "HeaderColour", &s->HeaderColour) ;
  for (int p = mppPlain + 1 ; p < mppCount ; p++)
    s->PartSet [p] = ReadColour (file, (std::string ("Colour") + PartNames [p]).c_str (), &s->Parts [p]) ;
  s->MaxLines = ReadNumber (file, "MaxLines", MessagePaneMinMaxLines, MessagePaneMaxMaxLines, MessagePaneDefaultMaxLines) ;
  s->RememberStates = ReadNumber (file, "RememberStates", 0, 1, 1) != 0 ;
  s->Zoom = ReadSigned (file, "Zoom", MessagePaneMinZoom, MessagePaneMaxZoom, 0) ;
}

bool MessageSettingsWrite (const char *file, const MessageSettings *s)
{
  bool        ok = true ;

  if (file == NULL)
    return (false) ;
  ok = Put (file, "Font", s->FontName.empty () ? NULL : s->FontName.c_str ()) && ok ;
  ok = Put (file, "FontSize", s->FontSizeCenti > 0 ? SizeText (s->FontSizeCenti).c_str () : NULL) && ok ;
  ok = PutNumber (file, "Wrap", s->Wrap) && ok ;
  ok = PutNumber (file, "WrapWidth", s->WrapWidth) && ok ;
  ok = PutNumber (file, "Indent", s->Indent) && ok ;
  for (int k = 0 ; k < mpkCount ; k++)
  {
    std::string name = KindNames [k] ;
    ok = Put (file, ("Colour" + name).c_str (), s->ColourSet [k] ? ColourText (s->Colours [k]).c_str () : NULL) && ok ;
    if (s->Weights [k] == MessageWeightDefault)
      ok = Put (file, ("Weight" + name).c_str (), NULL) && ok ;
    else
      ok = PutNumber (file, ("Weight" + name).c_str (), s->Weights [k]) && ok ;
  }
  ok = PutNumber (file, "HeaderWeight", s->HeaderWeight) && ok ;
  ok = Put (file, "HeaderColour", s->HeaderColourSet ? ColourText (s->HeaderColour).c_str () : NULL) && ok ;
  for (int p = mppPlain + 1 ; p < mppCount ; p++)
    ok = Put (file, (std::string ("Colour") + PartNames [p]).c_str (), s->PartSet [p] ? ColourText (s->Parts [p]).c_str () : NULL) && ok ;
  ok = PutNumber (file, "MaxLines", s->MaxLines) && ok ;
  ok = PutNumber (file, "RememberStates", s->RememberStates) && ok ;
  ok = PutNumber (file, "Zoom", s->Zoom) && ok ;
  return (ok) ;
}

bool MessageZoomWrite (const char *file, int zoom)
{
  return (file != NULL && PutNumber (file, "Zoom", zoom)) ;
}

void MessageBlocksRead (const char *file, const MessageBlockSwitch *blocks, int count)
{
  for (int i = 0 ; i < count ; i++)
    if (blocks [i].Value != NULL)
      *blocks [i].Value = ReadNumber (file, (std::string ("Open") + blocks [i].Key).c_str (), 0, 1, blocks [i].Default) != 0 ;
}

bool MessageBlocksWrite (const char *file, const MessageBlockSwitch *blocks, int count)
{
  bool        ok = true ;

  for (int i = 0 ; i < count ; i++)
    if (blocks [i].Value != NULL)
      ok = PutNumber (file, (std::string ("Open") + blocks [i].Key).c_str (), *blocks [i].Value) && ok ;
  return (ok) ;
}

bool MessageOldFontRead (const char *file)
{
  return (ReadNumber (file, "OldFontRead", 0, 1, 0) != 0) ;
}

void MessageSetOldFontRead (const char *file)
{
  PutNumber (file, "OldFontRead", 1) ;
}

//------------------------------------------------------------------------------------------------------------------------

double MessageContrast (COLORREF a, COLORREF b)
{
  double la = Luminance (a) ;
  double lb = Luminance (b) ;

  return (la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05)) ;
}

void MessageSchemeColours (COLORREF back, COLORREF text, COLORREF directive, COLORREF colours [mpkCount])
{
  bool        dark = DarkBackground (back) ;

  colours [mpkNormal] = Readable (text, back) ;
  colours [mpkWarning] = Readable (dark ? RGB (255, 190, 64) : RGB (160, 90, 0), back) ;
  colours [mpkError] = Readable (dark ? RGB (255, 110, 110) : RGB (200, 0, 0), back) ;
  colours [mpkDebug] = Readable (directive, back) ;
  colours [mpkDivider] = colours [mpkNormal] ;
}

void MessagePartColours (COLORREF back, const COLORREF kinds [mpkCount], COLORREF parts [mppCount])
{
  bool        dark = DarkBackground (back) ;
  COLORREF    text = kinds [mpkNormal] ;

  parts [mppPlain] = text ;
  parts [mppValue] = Readable (dark ? RGB (121, 192, 255) : RGB (5, 80, 174), back) ;
  parts [mppOn] = Readable (dark ? RGB (86, 211, 100) : RGB (26, 127, 55), back) ;
  parts [mppQuiet] = Readable (Blend (back, text, QuietPercent), back) ;
  parts [mppOff] = parts [mppQuiet] ;
  parts [mppLeader] = Blend (back, text, LeaderPercent) ;
  parts [mppTitle] = Readable (dark ? RGB (200, 155, 255) : RGB (102, 57, 186), back) ;
  parts [mppGood] = parts [mppOn] ;
  parts [mppCaution] = kinds [mpkWarning] ;
  parts [mppBad] = kinds [mpkError] ;
}

void MessageSettingsToStyle (const MessageSettings *s, const char *editorFont, int editorSizeCenti, int editorWeight,
                             COLORREF back, const COLORREF scheme [mpkCount], MessagePaneStyle *style,
                             std::string *fontStorage)
{
  bool        ownFont = !s->FontName.empty () ;

  *fontStorage = ownFont ? s->FontName : std::string (editorFont != NULL ? editorFont : "") ;
  style->FontName = fontStorage->c_str () ;
  style->FontSizeCenti = s->FontSizeCenti > 0 ? s->FontSizeCenti : editorSizeCenti > 0 ? editorSizeCenti : 825 ;
  style->FontWeight = ownFont || editorWeight < 100 || editorWeight > 900 ? FW_NORMAL : editorWeight ;
  style->Wrap = s->Wrap ;
  style->WrapWidth = s->WrapWidth ;
  style->Background = back ;
  for (int k = 0 ; k < mpkCount ; k++)
  {
    style->Colours [k] = s->ColourSet [k] ? s->Colours [k] : scheme [k] ;
    style->Weights [k] = s->Weights [k] ;
  }
  style->HeaderWeight = s->HeaderWeight ;
  style->HeaderColourSet = s->HeaderColourSet ;
  style->HeaderColour = s->HeaderColour ;
  // the parts: worked out from the kinds' colours as they now are, then what the user chose
  MessagePartColours (back, style->Colours, style->Parts) ;
  if (s->HeaderColourSet)
    style->Parts [mppTitle] = s->HeaderColour ;
  for (int p = mppPlain + 1 ; p < mppCount ; p++)
    if (s->PartSet [p])
      style->Parts [p] = s->Parts [p] ;
  style->Indent = s->Indent ;
  style->Zoom = s->Zoom ;
}
