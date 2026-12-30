//******************************************************************************
///
/// @file windows/pvunderlaygui.cpp
///
/// The render shown under the text of a pane: the panes, the settings and the
/// timer.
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

// Everything here runs on the UI thread, except UnderlayHidesRenderWindow (the worker thread asks it when a render's
// window is to be shown), which only reads three settings.
//
// Each Scintilla window of the editor (one a file) and of the message pane is known here from its making to its going
// (UnderlayPaneOpened, UnderlayPaneClosing). While the underlay is on for its kind (and Windows' high contrast is off)
// the window has the function Backdrop, which Scintilla calls in its paint for each line's rectangle. There is one
// prepared image for each kind (the files' windows are of one size, and only one is shown at a time): the part the
// window shows of the picture as it is placed and scaled, with the alpha of the strength in effect. Backdrop copies
// rows from it; when the image is no longer what the window is to show (its plan, below), it prepares it again first,
// from the copy of the render's picture kept here (Picture), so that the render window is not read inside the paint.
//
// The picture is placed once (pvunderlay.h, the prepared image). Under a file's text its place is the room that text
// would have with no message pane under the window (EditUnderlayPlace, measured before the window paints and when the
// editor lays its windows out): the pane coming at a render's start, going at its end or being dragged changes what
// of the picture the window shows, never where the picture is or how large. With both kinds chosen and a file in view,
// the message pane shows the part it covers of that same picture (the place seen from the pane, through screen
// coordinates, so that it would hold for a pane that floats over the file's window as well), as strong column for
// column as the file's window shows it but no stronger than the pane's own text allows, and only while the file's
// window shows the picture: the picture runs on from the one window into the other. When the pane has the picture to
// itself (it alone is chosen, or the Messages tab is current) the picture is fitted to the pane's own text area.
// What a window's image is to be (its plan: its text area, the place, the strengths, whether it shows the picture at
// all) is worked out before each paint and compared with what the image was made for and with what the window last
// painted; a window whose plan changed without its own doing (the pane, when the file's window above it changed) is
// painted again.
//
// The copy of the picture is taken when the underlay comes on, while a render runs (the timer below) and once when the
// render ends. Its source is the render window's 8-bit picture, read under the lock that guards that window's bitmap
// (UnderlayCopyPicture, pvdisplay.cpp), and only when that bitmap holds pixels a render drew: the render window is
// cleared before every render, and from then until the render's first pixels (or for good, when it fails or is
// stopped before them) the copy held stays, with its owner, so that the panes go on showing the previous picture.
//
// The timer runs only while a render runs and the underlay is shown. Each time it fires it looks whether the picture
// has changed (UnderlayPictureChanges); if so it brings the owner up to date, copies the picture, prepares the shown
// kinds' images and invalidates their windows' text areas without erasing. It fires again after 200 ms or after ten
// times as long as that took, whichever is longer, so that the underlay takes no more than about a tenth of the UI
// thread's time.
//
// Whose picture it is (pvunderlay.h): each editor window knows the key of its file (UnderlayPaneFile), and is a member
// of the picture while the owner has that key; the message pane is always a member. Membership is worked out here,
// outside the paint, whenever the owner or a window's file changes; Backdrop reads the one flag and shows nothing in a
// window that is not a member. The owner is kept up to date also while the underlay is off, since switching it on
// later needs it; with the underlay off nothing else changes: no window has the function and no timer runs.
//
// A picture beside the text (pvunderlay.h, UnderlayBesideText) is stronger in the space right of the file's text. Each
// editor window keeps where its text ends (Edge, measured by the editor: EditUnderlayTextEdge), outside the paint: when
// something that can move it has happened (UnderlayPaneTextMoved), or the window's tab became current, it is marked to be
// measured, and it is measured once 250 ms have passed with no such change, while the picture stands beside the text and
// the window shows it. The editor's prepared image records the edge it was made for, and is made again only when the
// shown window's edge is another.
//
// The picture is held back on the caret's line (in the editor) and on every row a selection touches (in both panes),
// with a fade above and below ([RenderWindow] UnderlayLine and UnderlayLineFade; the rule is in pvunderlay.h). Nothing
// is drawn over the picture for it: Backdrop lowers the alpha of the rows it copies. Each window keeps the rows as
// ranges of its pixel rows (Rows), measured by the editor (UnderlayMeasureRows) when the window is about to paint and
// shows the picture (UnderlayPanePaint), not after a pause: every change of the caret, a selection or the view is
// followed by a paint. Scintilla repaints only the lines whose own drawing changed, so when the rows changed the pixel
// rows of the ranges that went and of those that came, with their fades, are added to that paint.

#include <windows.h>
#include <string.h>

#include <algorithm>
#include <list>
#include <new>
#include <set>
#include <string>
#include <vector>

#include "Scintilla.h"

#include "pvunderlaygui.h"

// (the program is built for Windows versions that knew no sideways wheel; Windows sends it all the same)
#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif

namespace povwin
{

namespace
{

const int             MinInterval = 200 ;           // ms between two looks at the picture, at least
const int             TimeFactor = 10 ;             // ... and at least this many times as long as the last took
const UINT            MeasurePause = 250 ;          // ms with no change before where the text ends is measured

// the status line's text while the current tab shows an earlier picture under its text
const char            EarlierText [] = "The picture behind the text is from before the latest changes." ;

// What a window's image is to be: all that it depends on, apart from the picture itself and the size and position chosen
struct Plan
{
  bool                Shows ;                       // the window shows the picture at all
  UnderlayRect        Area ;                        // its text area (client coordinates)
  UnderlayRect        Place ;                       // the picture's place (client coordinates; pvunderlay.h)
  int                 Alpha ;                       // the picture's alpha, the same everywhere unless it is beside the text
  int                 Strength ;                    // beside the text (all 0, false and 255 otherwise): the strength,
  int                 Edge ;                        // where the file's text ends (a client x), whether the space right
  bool                Strong ;                      // of that is stronger, and the alpha nothing goes above
  int                 Cap ;

  Plan () : Shows (false), Alpha (0), Strength (0), Edge (0), Strong (false), Cap (255)
  {
    Area.Left = Area.Top = Area.Right = Area.Bottom = 0 ;
    Place = Area ;
  }
} ;

struct Pane
{
  HWND                Window ;
  int                 Kind ;
  bool                Set ;                         // the window has the function
  std::string         Key ;                         // its file's key (pvunderlay.h); empty: none
  std::string         Name ;                        // its file's name without the folder, for messages; empty: none
  bool                Member ;                      // its file belongs to the picture (the message pane: always)
  int                 Edge ;                        // where its text ends (EditUnderlayTextEdge); -1: in doubt
  bool                EdgeDirty ;                   // Edge is to be measured again
  UnderlayRows        Rows ;                        // the rows the picture is held back on (UnderlayMeasureRows) ...
  int                 RowHeight ;                   // ... and the height of a text row they were measured with
  int                 AreaLeft ;                    // its text area's left and right as Scintilla gave them in its
  int                 AreaRight ;                   // last paint; -1: it has not painted yet
  bool                PlaceKnown ;                  // (a file's window) Place has been measured ...
  UnderlayRect        Place ;                       // ... the picture's place under its text (EditUnderlayPlace)
  Plan                Planned ;                     // what its image is to be, worked out before its paint ...
  Plan                Painted ;                     // ... and what it last painted with,
  int                 PaintedWidth ;                // for a client area of this size (0: it has not painted yet)
  int                 PaintedHeight ;

  Pane (HWND window, int kind) : Window (window), Kind (kind), Set (false), Member (kind == upkMessages), Edge (-1),
                                 EdgeDirty (kind == upkEditor), RowHeight (0), AreaLeft (-1), AreaRight (-1),
                                 PlaceKnown (false), PaintedWidth (0), PaintedHeight (0)
  {
    Place.Left = Place.Top = Place.Right = Place.Bottom = 0 ;
  }
} ;

struct KindState
{
  bool                Shown ;                       // chosen, and high contrast off
  bool                Styled ;                      // Text and Back are the pane's own
  COLORREF            Text ;
  COLORREF            Back ;
  int                 Alpha ;                       // of the strength in effect
  UnderlayImage       Image ;
  unsigned            ImageStamp ;                  // the copy of the picture (PictureStamp) the image was made from
  bool                Stale ;                       // the image must be prepared again before it is used
  Plan                Made ;                        // what the image was prepared for
} ;

UnderlaySettings      Settings = UnderlayDefaults () ;
UnderlaySettings      Stored = UnderlayDefaults () ;   // as the settings file has them: behind Settings during a drag
bool                  HighContrast ;
bool                  Rendering ;
std::list<Pane>       Panes ;                       // a list: Backdrop is given the address of an element
KindState             Kinds [2] ;
std::vector<unsigned char> Picture ;               // the copy of the render's picture (UnderlayCopyPicture)
std::vector<unsigned char> Incoming ;              // a copy being taken; it becomes Picture when there is one
int                   PictureWidth ;
int                   PictureHeight ;
bool                  PictureValid ;
unsigned              PictureGeneration ;           // the generation of the copy held
volatile bool         KeptBack ;                    // a render's window was kept hidden (UnderlayKeptRenderWindowBack)
unsigned              PictureSeen ;                 // UnderlayPictureChanges () when it was copied
UINT_PTR              Timer ;
UINT                  TimerInterval ;
UINT_PTR              MeasureTimer ;                // where the text ends is measured when it fires
UnderlayJob           Job ;                         // the render started last
UnderlayOwner         Owner ;                       // whose the picture is
bool                  StatusShown ;                 // EarlierText is due in the status line and was put there
std::string           JobName ;                     // the main scene's name of the render started last, for messages
std::string           OwnerName ;                   // ... and of the render that made the picture
unsigned              PictureStamp ;                // counts the copies of the picture taken

// Peek at Render: the whole picture in a window over the current editor window's text, for as long as a key is held
// or until it is ended (UnderlayPeekCommand)
struct PeekState
{
  HWND                Window ;                      // the picture's window, a child of Editor; NULL: not shown
  HWND                Editor ;                      // the Scintilla window it covers
  UINT                Key ;                         // the key held to show it; 0: shown by a command, until ended
  HWND                Focus ;                       // the focus and the active window when it was shown: a change
  HWND                Active ;                      // ends it
  bool                OwnCopy ;                     // the picture was copied for it (no pane chosen): let go at the end
  bool                ClipAdded ;                   // WS_CLIPCHILDREN was added to Editor for it
  UINT_PTR            Watch ;                       // the timer that looks for what ends it
  std::string         Status ;                      // its status-line text
  std::vector<unsigned char> Bits ;                 // the picture fitted to the window, blue green red and a byte, rows
  UnderlayRect        Dest ;                        // from the top; where it is in the window
  int                 BitsWidth ;                   // the window's size and the copy (PictureStamp) Bits were made for
  int                 BitsHeight ;
  unsigned            BitsStamp ;
} ;

PeekState             Peek ;
UINT                  LastKey ;                     // the last key that went down (UnderlayPeekFilter) ...
bool                  LastKeyRepeat ;               // ... and whether it was a held key's repeat
const UINT            PeekWatchInterval = 100 ;     // ms between two looks at what ends Peek
const char            PeekClass [] = "PovRenderPeek" ;

void PeekEnd (void) ;

bool IsHighContrast (void)
{
  HIGHCONTRAST hc ;
  hc.cbSize = sizeof (hc) ;
  return (SystemParametersInfo (SPI_GETHIGHCONTRAST, sizeof (hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON) != 0) ;
}

bool KindChosen (int kind)
{
  return (!HighContrast && (Settings.Panes & (1 << kind)) != 0) ;
}

bool AnyShown (void)
{
  return (Kinds [upkEditor].Shown || Kinds [upkMessages].Shown) ;
}

// the largest strength the contrast of a kind's text on its background allows (UnderlayMaxStrength)
int KindLimit (const KindState &k)
{
  COLORREF text = k.Styled ? k.Text : GetSysColor (COLOR_WINDOWTEXT) ;
  COLORREF back = k.Styled ? k.Back : GetSysColor (COLOR_WINDOW) ;
  return (UnderlayMaxStrength (text, back, Settings.MinContrast / 10.0)) ;
}

// the strength in effect for a kind: the setting, limited by the contrast of the pane's text on its background
int KindStrength (const KindState &k)
{
  int limit = KindLimit (k) ;
  return (Settings.Strength < limit ? Settings.Strength : limit) ;
}

// The strength limit in effect: the smallest over the kinds of pane that show the picture, when it is below the setting;
// -1 when nothing limits it, or no pane shows the picture.
int StrengthLimit (void)
{
  int best = -1 ;

  for (int kind = 0 ; kind < 2 ; kind++)
  {
    if (!Kinds [kind].Shown)
      continue ;
    int limit = KindLimit (Kinds [kind]) ;
    if (limit < Settings.Strength && (best < 0 || limit < best))
      best = limit ;
  }
  return (best) ;
}

// the alpha in effect for a kind
int KindAlpha (const KindState &k)
{
  return (UnderlayAlpha (KindStrength (k))) ;
}

bool BesideText (void)
{
  return (UnderlayBesideText ((UnderlaySize) Settings.Size, Settings.Position)) ;
}

void FreeImage (UnderlayImage *image)
{
  std::vector<unsigned char> ().swap (image->Pixels) ;
  *image = UnderlayImage () ;
}

void FreePicture (void)
{
  std::vector<unsigned char> ().swap (Picture) ;
  std::vector<unsigned char> ().swap (Incoming) ;
  PictureWidth = PictureHeight = 0 ;
  PictureValid = false ;
}

// The render's picture copied again, with its generation, when the render window holds one (pixels a render drew).
// When it holds none (cleared for a new render that has drawn nothing yet, or no display at all) the copy held stays,
// and with it its owner: the panes go on showing the previous picture. Returns true when a new copy was taken.
bool CopyPicture (void)
{
  int                   width = 0 ;
  int                   height = 0 ;
  unsigned              generation = 0 ;

  PictureSeen = UnderlayPictureChanges () ;
  if (!UnderlayCopyPicture (&Incoming, &width, &height, &generation))
    return (false) ;
  Picture.swap (Incoming) ;
  PictureWidth = width ;
  PictureHeight = height ;
  PictureGeneration = generation ;
  PictureValid = true ;
  PictureStamp++ ;
  return (true) ;
}

bool SamePlan (const Plan &a, const Plan &b)
{
  return (a.Shows == b.Shows && UnderlaySameRect (a.Area, b.Area) && UnderlaySameRect (a.Place, b.Place) && a.Alpha == b.Alpha &&
          a.Strength == b.Strength && a.Edge == b.Edge && a.Strong == b.Strong && a.Cap == b.Cap) ;
}

// the file's window in view: the visible editor window; NULL while the Messages tab is current
Pane *FileInView (void)
{
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
    if (i->Kind == upkEditor && IsWindowVisible (i->Window))
      return (&*i) ;
  return (NULL) ;
}

// The file's window whose picture the message pane continues: with both kinds chosen, the file's window in view (the
// pane is under it; a pane floating over it would be the same). NULL when the pane has the picture to itself: it alone
// is chosen, or the Messages tab is current.
const Pane *Followed (const Pane &p)
{
  if (p.Kind != upkMessages || !Kinds [upkEditor].Shown || !Kinds [upkMessages].Shown)
    return (NULL) ;
  return (FileInView ()) ;
}

// What a window's image is to be now, for a client area and the text area of the window's last paint (the whole client
// area until it has painted). Nothing is asked of Scintilla.
Plan PlanFor (const Pane &p, const RECT &client)
{
  Plan                plan ;
  const KindState     &k = Kinds [p.Kind] ;
  bool                beside = BesideText () ;

  plan.Area.Left = p.AreaLeft >= 0 ? p.AreaLeft : 0 ;
  plan.Area.Top = 0 ;
  plan.Area.Right = p.AreaLeft >= 0 ? p.AreaRight : client.right ;
  plan.Area.Bottom = client.bottom ;
  if (p.Kind == upkEditor)
  {
    // a file's window: the picture in the room its text would have with no message pane under the window (its own
    // text area until that has been measured); beside the text, stronger right of where the file's text ends (in doubt:
    // at the place's right, which leaves no stronger part)
    plan.Shows = p.Member ;
    plan.Place = p.PlaceKnown ? p.Place : plan.Area ;
    plan.Alpha = k.Alpha ;
    if (beside)
    {
      plan.Strength = KindStrength (k) ;
      plan.Strong = true ;
      plan.Edge = p.Edge < 0 ? plan.Place.Right : plan.Place.Left + p.Edge ;
    }
    return (plan) ;
  }
  const Pane *file = Followed (p) ;
  if (file == NULL)
  {
    // the message pane with the picture to itself: placed in its own text area, with no stronger part
    plan.Shows = true ;
    plan.Place = plan.Area ;
    plan.Alpha = k.Alpha ;
    if (beside)
    {
      plan.Strength = KindStrength (k) ;
      plan.Edge = plan.Area.Right ;
    }
    return (plan) ;
  }
  // The message pane with a file's window in view: the part it covers of the picture as it is placed for that window,
  // shown while that window shows it. As strong as there, column for column, but no stronger than the contrast of the
  // pane's own text allows: messages run right across the pane, where the file's window has its strongest part.
  const KindState &fk = Kinds [upkEditor] ;
  int limit = KindLimit (k) ;
  int strength = KindStrength (fk) < limit ? KindStrength (fk) : limit ;
  POINT corners [2] = { { file->Place.Left, file->Place.Top }, { file->Place.Right, file->Place.Bottom } } ;
  plan.Shows = file->Member && file->PlaceKnown && fk.Alpha > 0 ;
  MapWindowPoints (file->Window, p.Window, corners, 2) ;
  plan.Place.Left = corners [0].x ;
  plan.Place.Top = corners [0].y ;
  plan.Place.Right = corners [1].x ;
  plan.Place.Bottom = corners [1].y ;
  plan.Alpha = UnderlayAlpha (strength) ;
  if (beside)
  {
    plan.Strength = KindStrength (fk) ;
    plan.Strong = true ;
    plan.Cap = UnderlayAlpha (limit) ;
    plan.Edge = file->Edge < 0 ? plan.Place.Right : plan.Place.Left + file->Edge ;
  }
  return (plan) ;
}

// A kind's image prepared for a client area and a plan. An image that shows the same picture in the same place already
// only gets the strength: a large picture is not scaled again at each step of it.
void Prepare (int kind, int width, int height, const Plan &plan)
{
  KindState &k = Kinds [kind] ;
  UnderlaySize size = (UnderlaySize) Settings.Size ;
  if (PictureValid && k.ImageStamp == PictureStamp &&
      UnderlayPreparedFor (k.Image, width, height, plan.Area, plan.Place, size, Settings.Position))
  {
    if (!BesideText ())
      UnderlaySetAlpha (&k.Image, (unsigned char) plan.Alpha) ;
  }
  else
  {
    UnderlayPrepare (&k.Image, width, height, plan.Area, plan.Place, PictureValid ? &Picture [0] : NULL, PictureWidth,
                     PictureHeight, size, Settings.Position, (unsigned char) plan.Alpha) ;
    k.ImageStamp = PictureStamp ;
  }
  if (BesideText ())
    UnderlayFadeColumns (&k.Image, plan.Strength, plan.Edge, plan.Strong, plan.Cap) ;
  k.Made = plan ;
  k.Stale = false ;
}

// A kind's image prepared again for the window of the kind that is in view and has painted (a new copy of the picture,
// another strength), outside its paint; with none, or one that shows no picture now, the image is marked to be
// prepared at the next paint that needs it.
void Refresh (int kind)
{
  KindState &k = Kinds [kind] ;
  RECT client ;

  k.Stale = true ;
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    if (i->Kind != kind || !i->Set || i->AreaLeft < 0 || !IsWindowVisible (i->Window) || !GetClientRect (i->Window, &client))
      continue ;
    if (client.right <= 0 || client.bottom <= 0)
      continue ;
    i->Planned = PlanFor (*i, client) ;
    if (i->Planned.Shows && i->Planned.Alpha > 0)
      Prepare (kind, client.right, client.bottom, i->Planned) ;
    return ;
  }
}

// a window's text area painted again, without erasing (the whole client area while its text area is not known)
void InvalidateText (const Pane &p)
{
  RECT r ;

  if (!GetClientRect (p.Window, &r))
    return ;
  if (p.AreaLeft > 0 && p.AreaLeft < r.right)
    r.left = p.AreaLeft ;
  InvalidateRect (p.Window, &r, FALSE) ;
}

// Every window in view but one looked at again: one that would not paint now what it last painted (the picture's
// place, its strength, or whether it shows the picture at all has changed without the window's own doing, as for the
// message pane when the file's window above it changes) is painted again.
void CheckOthers (const Pane *except)
{
  RECT client ;

  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    if (&*i == except || !i->Set || !Kinds [i->Kind].Shown || !IsWindowVisible (i->Window) || !GetClientRect (i->Window, &client))
      continue ;
    Plan plan = PlanFor (*i, client) ;
    if (i->PaintedWidth == client.right && i->PaintedHeight == client.bottom && SamePlan (plan, i->Painted))
      continue ;
    i->Planned = plan ;
    InvalidateText (*i) ;
  }
}

// The picture's place under a file's window measured (EditUnderlayPlace: Scintilla is asked, so never in its paint).
// Returns true when it is another than before.
bool MeasurePlace (Pane &p)
{
  UnderlayRect place = { 0, 0, 0, 0 } ;

  if (p.Kind != upkEditor)
    return (false) ;
  bool known = EditUnderlayPlace (p.Window, &place) ;
  if (known == p.PlaceKnown && (!known || UnderlaySameRect (place, p.Place)))
    return (false) ;
  p.PlaceKnown = known ;
  if (known)
    p.Place = place ;
  return (true) ;
}

void InvalidateKind (int kind)
{
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
    if (i->Kind == kind && i->Set)
      InvalidateText (*i) ;
}

// Scintilla's function (SciFnBackdrop), called in its paint: rows of the prepared image, prepared again first when
// it is not what the window is to show. No message is sent to Scintilla here.
int Backdrop (sptr_t ptr, const Sci_Rectangle *rc, Sci_Position, unsigned char *pixels)
{
  Pane *p = reinterpret_cast<Pane *> (ptr) ;
  RECT client ;

  if (p == NULL || rc == NULL || pixels == NULL || p->Kind < 0 || p->Kind > 1)
    return (0) ;
  KindState &k = Kinds [p->Kind] ;
  if (!k.Shown || !PictureValid || !GetClientRect (p->Window, &client))
    return (0) ;
  // The plan was worked out before this paint (UnderlayPanePaint), for the text area of the paint before. Scintilla
  // gives the text area as it is: when that is another (the first paint, a margin shown or hidden, a scroll bar), or
  // the client area is, the plan is worked out again here. Everything else it needs was measured outside the paint.
  if (p->AreaLeft != rc->left || p->AreaRight != rc->right || p->Planned.Area.Bottom != client.bottom)
  {
    p->AreaLeft = rc->left ;
    p->AreaRight = rc->right ;
    p->Planned = PlanFor (*p, client) ;
  }
  const Plan &plan = p->Planned ;
  p->Painted = plan ;
  p->PaintedWidth = client.right ;
  p->PaintedHeight = client.bottom ;
  // a window whose file does not belong to the picture shows none; nor does an alpha of 0 (a strength of 0, or a
  // contrast limit that allows none): no image is made for it
  if (!plan.Shows || plan.Alpha == 0)
    return (0) ;
  if (k.Stale || k.Image.ClientWidth != client.right || k.Image.ClientHeight != client.bottom || !SamePlan (k.Made, plan))
    Prepare (p->Kind, client.right, client.bottom, plan) ;
  UnderlayRect window = { rc->left, rc->top, rc->right, rc->bottom } ;
  // held back on the caret's line and the selections, as measured before this paint (UnderlayPanePaint)
  return (UnderlayCopyRows (k.Image, window, pixels, &p->Rows, Settings.LineFade * p->RowHeight, Settings.Line) ? 1 : 0) ;
}

// The pixel rows of a window whose look changed when its rows held back went from before to after: each range that is
// in one and not in the other, with fade pixel rows above and below it, across the text area (a range in both looks
// the same in both, since a row's factor depends only on its nearest range). Added to what the window paints next.
void InvalidateRows (const Pane &p, const UnderlayRows &before, const UnderlayRows &after, int fade)
{
  RECT client ;

  if (!GetClientRect (p.Window, &client))
    return ;
  int left = p.AreaLeft > 0 && p.AreaLeft < client.right ? p.AreaLeft : 0 ;
  for (int pass = 0 ; pass < 2 ; pass++)
  {
    const UnderlayRows &one = pass == 0 ? before : after ;
    const UnderlayRows &other = pass == 0 ? after : before ;
    for (int i = 0 ; i < one.Count ; i++)
    {
      const UnderlayRowRange &r = one.Ranges [i] ;
      bool both = false ;
      for (int j = 0 ; j < other.Count && !both ; j++)
        both = other.Ranges [j].Top == r.Top && other.Ranges [j].Bottom == r.Bottom ;
      if (both)
        continue ;
      RECT rows = { left, r.Top - fade, client.right, r.Bottom + fade } ;
      if (rows.top < client.top)
        rows.top = client.top ;
      if (rows.bottom > client.bottom)
        rows.bottom = client.bottom ;
      if (rows.bottom > rows.top)
        InvalidateRect (p.Window, &rows, FALSE) ;
    }
  }
}

void SetFunction (Pane &p, bool on)
{
  if (p.Set == on)
    return ;
  p.Set = on ;
  if (!IsWindow (p.Window))
    return ;
  if (on)
    SendMessage (p.Window, SCI_SETBACKDROPFUNCTION, (WPARAM) (SciFnBackdrop) Backdrop, (LPARAM) (sptr_t) &p) ;
  else
    SendMessage (p.Window, SCI_SETBACKDROPFUNCTION, 0, 0) ;
}

void MeasureSoon (bool restart) ;

// each window's membership worked out again; a window whose membership changed is painted again when it has the
// function
void Memberships (void)
{
  bool changed = false ;

  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    bool member = i->Kind == upkMessages || UnderlayOwnerHas (Owner, i->Key) ;
    if (member == i->Member)
      continue ;
    i->Member = member ;
    changed = true ;
    if (i->Set)
      InvalidateText (*i) ;
    // Peek ends when its file no longer belongs to the picture (a new picture of another render)
    if (!member && i->Window == Peek.Editor)
      PeekEnd () ;
  }
  // a window that comes to show the picture has its text measured, if that is due; and the message pane under a file's
  // window shows the picture while that window does
  if (changed)
  {
    MeasureSoon (false) ;
    CheckOthers (NULL) ;
  }
}

// the window of the current tab: the visible editor window, else the visible message pane (the Messages tab); NULL
// when neither is visible
const Pane *CurrentPane (void)
{
  const Pane *messages = NULL ;

  for (std::list<Pane>::const_iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    if (!IsWindowVisible (i->Window))
      continue ;
    if (i->Kind == upkEditor)
      return (&*i) ;
    messages = &*i ;
  }
  return (messages) ;
}

// whether a window shows the picture under its text now (the message pane with a file's window in view: while that
// window shows it)
bool ShowsPicture (const Pane &p)
{
  const KindState &k = Kinds [p.Kind] ;
  if (!k.Shown || k.Alpha == 0 || !PictureValid || !p.Member)
    return (false) ;
  const Pane *file = Followed (p) ;
  return (file == NULL || (file->Member && Kinds [upkEditor].Alpha > 0)) ;
}

// whether a window's text is to be measured now: an editor window marked for it, shown, showing the picture beside its
// text
bool MeasureDue (const Pane &p)
{
  return (p.Kind == upkEditor && p.EdgeDirty && BesideText () && ShowsPicture (p) && IsWindowVisible (p.Window)) ;
}

void KillMeasureTimer (void)
{
  if (MeasureTimer != 0)
    KillTimer (NULL, MeasureTimer) ;
  MeasureTimer = 0 ;
}

// where the text ends measured in each window for which it is due; a window whose edge changed is painted again
// (Backdrop then prepares the image for the new edge)
VOID CALLBACK MeasureProc (HWND, UINT, UINT_PTR, DWORD)
{
  bool changed = false ;

  KillMeasureTimer () ;
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    if (!MeasureDue (*i))
      continue ;
    int edge = -1 ;
    if (!EditUnderlayTextEdge (i->Window, &edge) || edge < 0)
      edge = -1 ;
    i->EdgeDirty = false ;
    if (edge == i->Edge)
      continue ;
    i->Edge = edge ;
    changed = true ;
    if (i->Set)
      InvalidateText (*i) ;
  }
  // (the message pane under the file's window is as strong as that window, column for column)
  if (changed)
    CheckOthers (NULL) ;
}

// The measuring timer started when a window's text is due to be measured, else stopped. Restart: after a change that
// can move the text, the pause starts again from now (so a run of typing is measured once it pauses); otherwise a
// timer already running is left to fire.
void MeasureSoon (bool restart)
{
  for (std::list<Pane>::const_iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    if (!MeasureDue (*i))
      continue ;
    if (MeasureTimer != 0 && !restart)
      return ;
    UINT_PTR id = SetTimer (NULL, MeasureTimer, MeasurePause, MeasureProc) ;
    if (id != 0)
      MeasureTimer = id ;
    return ;
  }
  KillMeasureTimer () ;
}

// The status line's text about an earlier picture. It is due while the current tab shows the picture under its text
// and the picture is earlier. It is put up when it becomes due, and again whenever the status line's message part is
// found empty while it is due (a menu's help text, or another passing message, is cleared when it ends), as the
// editor's start-up notices are; when it is no longer due it is taken down, if it is still what the status line says.
void StatusUpdate (void)
{
  const Pane *p = CurrentPane () ;
  bool due = p != NULL && ShowsPicture (*p) && UnderlayOwnerEarlier (Owner) ;

  // while Peek shows, the status line is Peek's (it names the earlier mark itself)
  if (Peek.Window != NULL)
    return ;
  if (due)
  {
    if (!StatusShown || UnderlayStatusText ().empty ())
      UnderlaySetStatusText (EarlierText) ;
    StatusShown = true ;
    return ;
  }
  if (StatusShown && UnderlayStatusText () == EarlierText)
    UnderlaySetStatusText ("") ;
  StatusShown = false ;
}

// the owner brought up to date (UnderlayFollowOwner) with the generation of the picture shown
void FollowOwnerAt (unsigned generation)
{
  std::set<std::string> read ;
  bool want = UnderlayOwnerWantsReadFiles (Owner, generation, Job) ;

  if (want)
    UnderlayReadFiles (&read) ;
  if (UnderlayOwnerFollow (&Owner, generation, Job, want ? &read : NULL))
  {
    // the name for messages: the job's, when the picture became the job's
    if (Owner.Job == Job.Id && Job.Id != 0)
      OwnerName = JobName ;
    Memberships () ;
    StatusUpdate () ;
  }
}

void KillTheTimer (void)
{
  if (Timer != 0)
    KillTimer (NULL, Timer) ;
  Timer = 0 ;
  TimerInterval = 0 ;
}

VOID CALLBACK TimerProc (HWND, UINT, UINT_PTR, DWORD) ;

void SetTheTimer (UINT interval)
{
  if (Timer != 0 && interval == TimerInterval)
    return ;
  UINT_PTR id = SetTimer (NULL, Timer, interval, TimerProc) ;
  if (id == 0)
    return ;
  Timer = id ;
  TimerInterval = interval ;
}

// the picture copied and the shown kinds' images prepared again, their windows invalidated; returns how long it took
// in ms
DWORD Rebuild (void)
{
  DWORD start = GetTickCount () ;
  if (!CopyPicture ())
    return (GetTickCount () - start) ;
  for (int kind = 0 ; kind < 2 ; kind++)
    if (Kinds [kind].Shown)
    {
      Refresh (kind) ;
      InvalidateKind (kind) ;
    }
  // a picture to show: the shown window's text is measured for it, if that is due (the first picture, say)
  MeasureSoon (false) ;
  // Peek follows the picture as the panes do
  if (Peek.Window != NULL)
    InvalidateRect (Peek.Window, NULL, FALSE) ;
  return (GetTickCount () - start) ;
}

// the timer is needed while a render runs and the underlay or Peek shows its picture
bool Following (void)
{
  return (Rendering && (AnyShown () || Peek.Window != NULL)) ;
}

VOID CALLBACK TimerProc (HWND, UINT, UINT_PTR, DWORD)
{
  if (!Following ())
  {
    KillTheTimer () ;
    return ;
  }
  if (UnderlayPictureChanges () == PictureSeen)
  {
    SetTheTimer (MinInterval) ;
    return ;
  }
  // the picture first: the owner follows the generation of the copy held
  DWORD start = GetTickCount () ;
  Rebuild () ;
  UnderlayFollowOwner () ;
  StatusUpdate () ;
  DWORD took = GetTickCount () - start ;
  SetTheTimer (took * TimeFactor > (DWORD) MinInterval ? took * TimeFactor : MinInterval) ;
}

// the timer runs while a render runs and the underlay (or Peek) is shown, and at no other time
void FollowTimer (void)
{
  if (Following ())
    SetTheTimer (TimerInterval != 0 ? TimerInterval : MinInterval) ;
  else
    KillTheTimer () ;
}

// everything made to follow Settings and HighContrast
void Update (void)
{
  // a change of settings ends Peek (it may let go of the picture Peek shows)
  PeekEnd () ;
  for (int kind = 0 ; kind < 2 ; kind++)
  {
    KindState &k = Kinds [kind] ;
    k.Shown = KindChosen (kind) ;
    k.Alpha = KindAlpha (k) ;
    if (!k.Shown)
      FreeImage (&k.Image) ;
  }
  if (AnyShown ())
  {
    // with no picture held (the underlay was off), the render window's as it is now; a copy that is held is kept up to
    // date by the timer and at a render's end, so that a change of settings, which comes many times a second while a
    // slider is dragged, copies none; then whose it is
    if (!PictureValid)
      CopyPicture () ;
    UnderlayFollowOwner () ;
    for (int kind = 0 ; kind < 2 ; kind++)
      if (Kinds [kind].Shown)
        Refresh (kind) ;
  }
  else
    FreePicture () ;
  // a place beside the text chosen (or the underlay switched on with one): the text of the shown window measured, if that
  // is due
  MeasureSoon (false) ;
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    bool was = i->Set ;
    SetFunction (*i, Kinds [i->Kind].Shown) ;
    // a window that keeps its function shows the new image (setting or removing the function redraws by itself)
    if (was && i->Set)
      InvalidateText (*i) ;
  }
  FollowTimer () ;
  StatusUpdate () ;
}

std::list<Pane>::iterator Find (HWND window)
{
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
    if (i->Window == window)
      return (i) ;
  return (Panes.end ()) ;
}

// whether the picture of the render in hand is on show (UnderlayPictureOnShow); read: the session's files read
bool OnShow (const std::set<std::string> &read)
{
  for (std::list<Pane>::const_iterator i = Panes.begin () ; i != Panes.end () ; ++i)
  {
    const KindState &k = Kinds [i->Kind] ;
    if (!IsWindowVisible (i->Window) || !k.Shown || k.Alpha == 0)
      continue ;
    // (the message pane with a file's window in view shows the picture with that window, which is asked itself)
    if (i->Kind == upkMessages ? Followed (*i) == NULL : UnderlayJobHas (Job, read, i->Key))
      return (true) ;
  }
  return (false) ;
}

// a render's window kept hidden is shown when its picture is no longer to be seen behind the text (a change of tab does not
// come here)
void ShowKeptWindow (void)
{
  if (!KeptBack)
    return ;
  if (UnderlayHidesRenderWindow () && UnderlayPictureOnShow ())
    return ;
  KeptBack = false ;
  UnderlayShowRenderWindow () ;
}

// what a change of the settings does to the render window
void FollowRenderWindow (const UnderlaySettings &Old)
{
  // (asked first: finding out what is on show takes the list of all files read, and a slider that is dragged comes here
  // many times a second)
  if (Old.Panes == Settings.Panes && Old.HideRenderWindow == Settings.HideRenderWindow)
    return ;
  switch (UnderlayRenderWindowStep (Old, Settings, UnderlayPictureOnShow (), UnderlayRenderWindowVisible (), KeptBack))
  {
    case uwsShow :
         KeptBack = false ;
         UnderlayShowRenderWindow () ;
         break ;

    case uwsHide :
         UnderlayHideRenderWindow () ;
         KeptBack = true ;
         break ;

    case uwsNone :
         break ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// Peek at Render. Its window covers the whole client area of the current editor window, in the pane's background
// color, with the whole picture (the copy held here) fitted (Fit's rule, enlarging too), centered, at full strength.
// It never takes the focus, and nothing in the editor is changed: while it shows, the message loop gives it the keys
// first (UnderlayPeekFilter) and the editor gets none of them. It ends on Escape, a click on it, the key that showed it
// going up, the command again, another tab, the focus or the active window changing, a menu or a dialog, a change of
// settings, the picture no longer belonging to the file, the window going, and the program ending.

// the file part of a name ("Spheres.pov")
std::string FilePart (const char *Name)
{
  if (Name == NULL)
    return (std::string ()) ;
  const char *s = Name ;
  for (const char *p = Name ; *p != '\0' ; p++)
    if (*p == '\\' || *p == '/' || *p == ':')
      s = p + 1 ;
  return (std::string (s)) ;
}

COLORREF EditorBack (void)
{
  const KindState &k = Kinds [upkEditor] ;
  return (k.Styled ? k.Back : GetSysColor (COLOR_WINDOW)) ;
}

// the picture fitted to a window of width x height, as 32-bit rows for SetDIBitsToDevice; made again only for another
// size or another copy of the picture
void PeekBits (int width, int height)
{
  if (Peek.BitsWidth == width && Peek.BitsHeight == height && Peek.BitsStamp == PictureStamp && !Peek.Bits.empty ())
    return ;
  Peek.BitsWidth = width ;
  Peek.BitsHeight = height ;
  Peek.BitsStamp = PictureStamp ;
  std::vector<unsigned char> ().swap (Peek.Bits) ;
  UnderlayRect s ;
  UnderlayPlace (UnderlaySize::Fit, upoMiddle, PictureValid ? PictureWidth : 0, PictureHeight, width, height, &Peek.Dest, &s) ;
  if (!PictureValid || UnderlayEmpty (Peek.Dest) || UnderlayEmpty (s))
    return ;
  int w = Peek.Dest.Right - Peek.Dest.Left ;
  int h = Peek.Dest.Bottom - Peek.Dest.Top ;
  try
  {
    Peek.Bits.resize (UnderlayImageBytes (w, h)) ;
  }
  catch (std::bad_alloc&)
  {
    std::vector<unsigned char> ().swap (Peek.Bits) ;
    return ;
  }
  UnderlayScale (&Picture [0], PictureWidth, PictureHeight, s, &Peek.Bits [0], w, h, (size_t) w * 4, 255) ;
  // red, green, blue, alpha to the bitmap's blue, green, red and an unused byte
  for (size_t i = 0 ; i < Peek.Bits.size () ; i += 4)
    std::swap (Peek.Bits [i], Peek.Bits [i + 2]) ;
}

void PeekPaint (HWND window)
{
  PAINTSTRUCT ps ;
  RECT        rc ;

  HDC dc = BeginPaint (window, &ps) ;
  GetClientRect (window, &rc) ;
  PeekBits (rc.right, rc.bottom) ;
  HBRUSH back = CreateSolidBrush (EditorBack ()) ;
  if (Peek.Bits.empty ())
    FillRect (dc, &rc, back) ;
  else
  {
    const UnderlayRect &d = Peek.Dest ;
    RECT parts [4] =
    {
      { 0, 0, rc.right, d.Top },
      { 0, d.Bottom, rc.right, rc.bottom },
      { 0, d.Top, d.Left, d.Bottom },
      { d.Right, d.Top, rc.right, d.Bottom },
    } ;
    for (int i = 0 ; i < 4 ; i++)
      if (parts [i].right > parts [i].left && parts [i].bottom > parts [i].top)
        FillRect (dc, &parts [i], back) ;
    BITMAPINFO bi ;
    memset (&bi, 0, sizeof (bi)) ;
    bi.bmiHeader.biSize = sizeof (bi.bmiHeader) ;
    bi.bmiHeader.biWidth = d.Right - d.Left ;
    bi.bmiHeader.biHeight = -(d.Bottom - d.Top) ;   // rows from the top
    bi.bmiHeader.biPlanes = 1 ;
    bi.bmiHeader.biBitCount = 32 ;
    bi.bmiHeader.biCompression = BI_RGB ;
    SetDIBitsToDevice (dc, d.Left, d.Top, d.Right - d.Left, d.Bottom - d.Top, 0, 0, 0, d.Bottom - d.Top, &Peek.Bits [0],
                       &bi, DIB_RGB_COLORS) ;
  }
  DeleteObject (back) ;
  EndPaint (window, &ps) ;
}

LRESULT CALLBACK PeekProc (HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_PAINT :
         PeekPaint (window) ;
         return (0) ;

    case WM_ERASEBKGND :
         return (1) ;

    // a click on the picture ends Peek and goes no further; the focus stays where it is
    case WM_MOUSEACTIVATE :
         return (MA_NOACTIVATE) ;

    case WM_LBUTTONDOWN :
    case WM_RBUTTONDOWN :
    case WM_MBUTTONDOWN :
    case WM_XBUTTONDOWN :
         if (window == Peek.Window)
           PeekEnd () ;
         return (0) ;

    // the wheel would scroll the editor (a child passes it to its parent)
    case WM_MOUSEWHEEL :
    case WM_MOUSEHWHEEL :
         return (0) ;
  }
  return (DefWindowProc (window, message, wParam, lParam)) ;
}

// whether what Peek began with still holds: the editor window shown, the same focus and active window, no menu or
// window move under way; else it ends. Returns whether it still shows.
bool PeekHolds (void)
{
  if (Peek.Window == NULL)
    return (false) ;
  GUITHREADINFO gti ;
  memset (&gti, 0, sizeof (gti)) ;
  gti.cbSize = sizeof (gti) ;
  if (!IsWindow (Peek.Editor) || !IsWindowVisible (Peek.Editor) ||
      (GetGUIThreadInfo (GetCurrentThreadId (), &gti) &&
       ((gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0 ||
        gti.hwndFocus != Peek.Focus || gti.hwndActive != Peek.Active)))
  {
    PeekEnd () ;
    return (false) ;
  }
  return (true) ;
}

VOID CALLBACK PeekWatchProc (HWND, UINT, UINT_PTR, DWORD)
{
  if (!PeekHolds ())
    return ;
  // the window follows the editor window's size
  RECT editor ;
  RECT mine ;
  if (GetClientRect (Peek.Editor, &editor) && GetClientRect (Peek.Window, &mine) &&
      (editor.right != mine.right || editor.bottom != mine.bottom))
    MoveWindow (Peek.Window, 0, 0, editor.right, editor.bottom, TRUE) ;
  // its text in the status line, put up again when something cleared it
  if (UnderlayStatusText ().empty ())
    UnderlaySetStatusText (Peek.Status.c_str ()) ;
}

void PeekEnd (void)
{
  if (Peek.Window == NULL)
    return ;
  HWND window = Peek.Window ;
  Peek.Window = NULL ;
  if (Peek.Watch != 0)
    KillTimer (NULL, Peek.Watch) ;
  Peek.Watch = 0 ;
  DestroyWindow (window) ;
  if (Peek.ClipAdded && IsWindow (Peek.Editor))
    SetWindowLongPtr (Peek.Editor, GWL_STYLE, GetWindowLongPtr (Peek.Editor, GWL_STYLE) & ~(LONG_PTR) WS_CLIPCHILDREN) ;
  Peek.ClipAdded = false ;
  Peek.Editor = NULL ;
  Peek.Key = 0 ;
  if (UnderlayStatusText () == Peek.Status)
    UnderlaySetStatusText ("") ;
  // the copy taken for Peek alone goes
  if (Peek.OwnCopy && !AnyShown ())
    FreePicture () ;
  Peek.OwnCopy = false ;
  std::vector<unsigned char> ().swap (Peek.Bits) ;
  Peek.BitsWidth = Peek.BitsHeight = 0 ;
  FollowTimer () ;
  StatusShown = false ;
  StatusUpdate () ;
}

// The picture for Peek: the copy held, or with none held (no pane chosen) the render window's as it is now; then the
// owner brought up to date. Returns true when a copy was taken here (to be let go when nothing needs it).
bool PeekPicture (void)
{
  bool copied = !PictureValid && !HighContrast && CopyPicture () ;
  UnderlayFollowOwner () ;
  return (copied) ;
}

// why Peek may not show now, with a picture to show (picture) or none; empty when it may
std::string PeekRefusal (bool picture)
{
  const Pane *p = CurrentPane () ;

  if (HighContrast)
    return ("Not shown while Windows high contrast is on.") ;
  if (!picture)
    return ("There is no picture to show yet.") ;
  if (p == NULL || p->Kind != upkEditor)
    return ("Peek at Render shows the picture in place of a file's text.") ;
  if (!p->Member)
    return ((p->Name.empty () ? std::string ("This file") : "\"" + p->Name + "\"") + " was not part of the render" +
            (OwnerName.empty () ? std::string (".") : " of \"" + OwnerName + "\".")) ;
  return (std::string ()) ;
}

void PeekShow (UINT key, bool ownCopy)
{
  static bool registered ;
  const Pane  *p = CurrentPane () ;
  HINSTANCE   instance = GetModuleHandle (NULL) ;
  RECT        rc ;

  if (p == NULL || !GetClientRect (p->Window, &rc))
    return ;
  if (!registered)
  {
    WNDCLASSEX wc ;
    memset (&wc, 0, sizeof (wc)) ;
    wc.cbSize = sizeof (wc) ;
    wc.style = CS_HREDRAW | CS_VREDRAW ;
    wc.lpfnWndProc = PeekProc ;
    wc.hInstance = instance ;
    wc.hCursor = LoadCursor (NULL, IDC_ARROW) ;
    wc.lpszClassName = PeekClass ;
    registered = RegisterClassEx (&wc) != 0 ;
    if (!registered)
      return ;
  }
  Peek.Editor = p->Window ;
  Peek.Key = key ;
  Peek.OwnCopy = ownCopy ;
  Peek.Focus = GetFocus () ;
  Peek.Active = GetActiveWindow () ;
  // the editor draws around its child, not over it
  LONG_PTR style = GetWindowLongPtr (Peek.Editor, GWL_STYLE) ;
  Peek.ClipAdded = (style & WS_CLIPCHILDREN) == 0 ;
  if (Peek.ClipAdded)
    SetWindowLongPtr (Peek.Editor, GWL_STYLE, style | WS_CLIPCHILDREN) ;
  Peek.Window = CreateWindowEx (0, PeekClass, "", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, rc.right, rc.bottom,
                                Peek.Editor, NULL, instance, NULL) ;
  if (Peek.Window == NULL)
  {
    if (Peek.ClipAdded)
      SetWindowLongPtr (Peek.Editor, GWL_STYLE, style) ;
    Peek.ClipAdded = false ;
    Peek.Editor = NULL ;
    if (ownCopy && !AnyShown ())
      FreePicture () ;
    Peek.OwnCopy = false ;
    return ;
  }
  SetWindowPos (Peek.Window, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) ;
  Peek.Status = "\"" + OwnerName + "\"" + (UnderlayOwnerEarlier (Owner) ? ", from before the latest changes" : "") +
                " \xB7 Click the picture or press Esc to return." ;
  UnderlaySetStatusText (Peek.Status.c_str ()) ;
  StatusShown = false ;
  Peek.Watch = SetTimer (NULL, 0, PeekWatchInterval, PeekWatchProc) ;
  FollowTimer () ;
}

}
// end of the anonymous namespace

void UnderlayPaneOpened (HWND Window, int Kind)
{
  if (Window == NULL || Kind < upkEditor || Kind > upkMessages || Find (Window) != Panes.end ())
    return ;
  Panes.push_back (Pane (Window, Kind)) ;
  if (Kinds [Kind].Shown)
  {
    if (!PictureValid && CopyPicture ())
      UnderlayFollowOwner () ;
    SetFunction (Panes.back (), true) ;
  }
}

void UnderlayPaneClosing (HWND Window)
{
  std::list<Pane>::iterator i = Find (Window) ;
  if (i == Panes.end ())
    return ;
  if (Window == Peek.Editor)
    PeekEnd () ;
  SetFunction (*i, false) ;
  Panes.erase (i) ;
}

void UnderlayPaneStyled (HWND Window, COLORREF Text, COLORREF Back)
{
  std::list<Pane>::iterator i = Find (Window) ;
  if (i == Panes.end ())
    return ;
  KindState &k = Kinds [i->Kind] ;
  if (k.Styled && k.Text == Text && k.Back == Back)
    return ;
  k.Styled = true ;
  k.Text = Text ;
  k.Back = Back ;
  int alpha = KindAlpha (k) ;
  if (alpha != k.Alpha)
  {
    k.Alpha = alpha ;
    if (k.Shown)
    {
      Refresh (i->Kind) ;
      InvalidateKind (i->Kind) ;
    }
  }
  // (the message pane under a file's window goes by both panes' colors: that window's strength, its own limit)
  CheckOthers (NULL) ;
}

void UnderlayPaneFile (HWND Window, const char *FileName)
{
  std::list<Pane>::iterator i = Find (Window) ;
  if (i == Panes.end () || i->Kind != upkEditor)
    return ;
  i->Name = FileName != NULL && *FileName != '\0' ? FilePart (FileName) : std::string () ;
  std::string key = UnderlayFileKey (FileName) ;
  if (key == i->Key)
    return ;
  i->Key = key ;
  Memberships () ;
  StatusUpdate () ;
}

void UnderlayPaneTextChanged (HWND Window)
{
  std::list<Pane>::iterator i = Find (Window) ;
  if (i == Panes.end () || i->Kind != upkEditor)
    return ;
  UnderlayTextChanged (&Job, &Owner, i->Key) ;
  StatusUpdate () ;
}

void UnderlayPaneTextMoved (HWND Window)
{
  std::list<Pane>::iterator i = Find (Window) ;
  if (i == Panes.end () || i->Kind != upkEditor)
    return ;
  i->EdgeDirty = true ;
  // the pause starts again: typing is measured once it stops (nothing runs while no picture stands beside this text)
  if (MeasureDue (*i))
    MeasureSoon (true) ;
}

void UnderlayTabChanged (void)
{
  // Peek ends with its tab
  PeekEnd () ;
  // the window now shown is measured once the pause has passed (its text, its zoom or the editor's settings may have
  // changed while another tab was current)
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
    if (i->Kind == upkEditor && IsWindowVisible (i->Window))
      i->EdgeDirty = true ;
  MeasureSoon (true) ;
  // another file's window in view, or none: the picture's place under it, and what the message pane shows with it
  UnderlayPanesMoved () ;
}

void UnderlayPanesMoved (void)
{
  if (!AnyShown ())
    return ;
  Pane *file = FileInView () ;
  if (file != NULL && file->Set)
    MeasurePlace (*file) ;
  CheckOthers (NULL) ;
}

void UnderlayPeekCommand (bool FromKey)
{
  // a held key's repeats change nothing (they do not end what the key showed, nor show it again once ended)
  if (FromKey && LastKeyRepeat)
    return ;
  if (Peek.Window != NULL)
  {
    PeekEnd () ;
    return ;
  }
  bool copied = PeekPicture () ;
  std::string why = PeekRefusal (PictureValid) ;
  if (!why.empty ())
  {
    if (copied && !AnyShown ())
      FreePicture () ;
    UnderlaySetStatusText (why.c_str ()) ;
    return ;
  }
  PeekShow (FromKey ? LastKey : 0, copied && !AnyShown ()) ;
}

bool UnderlayPeekAvailable (void)
{
  if (Peek.Window != NULL)
    return (true) ;
  // With a copy held, that copy; else the render window is only asked whether it holds a picture a render drew, and of
  // which generation, under its lock: nothing is copied for the question (the copy is taken when Peek shows)
  unsigned generation = PictureGeneration ;
  bool picture = PictureValid ;
  if (!PictureValid)
    picture = UnderlayCopyPicture (NULL, NULL, NULL, &generation) && !HighContrast ;
  FollowOwnerAt (generation) ;
  return (PeekRefusal (picture).empty ()) ;
}

void UnderlayPeekEnd (void)
{
  PeekEnd () ;
}

int UnderlayPeekFilter (const MSG *Message)
{
  if (Message == NULL)
    return (0) ;
  if (Message->message == WM_KEYDOWN || Message->message == WM_SYSKEYDOWN)
  {
    LastKey = (UINT) Message->wParam ;
    LastKeyRepeat = (Message->lParam & 0x40000000) != 0 ;
  }
  if (!PeekHolds ())
    return (0) ;
  bool editor = Message->hwnd == Peek.Editor ;
  switch (Message->message)
  {
    case WM_KEYDOWN :
    case WM_SYSKEYDOWN :
         if (Message->wParam == VK_ESCAPE)
         {
           PeekEnd () ;
           return (1) ;
         }
         // the held key's repeats
         if (Peek.Key != 0 && Message->wParam == Peek.Key)
           return (1) ;
         // a key meant for the editor may still be a main-window command (the command again ends Peek); else it is
         // dropped, so that no character is made of it
         return (editor ? 2 : 0) ;

    case WM_KEYUP :
    case WM_SYSKEYUP :
         if (Peek.Key != 0 && Message->wParam == Peek.Key)
         {
           PeekEnd () ;
           return (1) ;
         }
         return (editor ? 1 : 0) ;

    case WM_CHAR :
    case WM_SYSCHAR :
    case WM_DEADCHAR :
    case WM_SYSDEADCHAR :
    case WM_UNICHAR :
    case WM_IME_CHAR :
    case WM_MOUSEWHEEL :
    case WM_MOUSEHWHEEL :
         return (editor ? 1 : 0) ;
  }
  return (0) ;
}

void UnderlayPanePaint (HWND Window)
{
  std::list<Pane>::iterator i = Find (Window) ;
  if (i == Panes.end ())
    return ;
  Pane &p = *i ;
  // What the window's image is to be is worked out here, before the paint and not in it. For a file's window the
  // picture's place is measured first; and the message pane under it, which shows a part of the same picture, is
  // painted again when what it is to show has changed with this window (its place, its strength, its file).
  RECT client ;
  if (p.Set && Kinds [p.Kind].Shown && GetClientRect (p.Window, &client))
  {
    if (p.Kind == upkEditor)
      MeasurePlace (p) ;
    p.Planned = PlanFor (p, client) ;
    if (p.Kind == upkEditor)
      CheckOthers (&p) ;
  }
  // (nothing is measured while the window does not show the picture, or nothing is held back)
  if (!p.Set || !ShowsPicture (p) || Settings.Line <= 0)
  {
    p.Rows = UnderlayRows () ;
    return ;
  }
  UnderlayRows rows ;
  int height = p.RowHeight ;
  if (!UnderlayMeasureRows (p.Window, p.Kind == upkEditor, Settings.LineFade, &rows, &height))
    rows = UnderlayRows () ;
  if (height == p.RowHeight && UnderlaySameRows (rows, p.Rows))
    return ;
  // another row height (the zoom, the font) repaints the whole window anyway: Scintilla lays every line out again
  if (height == p.RowHeight)
    InvalidateRows (p, p.Rows, rows, Settings.LineFade * height) ;
  else
    InvalidateText (p) ;
  p.Rows = rows ;
  p.RowHeight = height ;
}

void UnderlayLoad (const UnderlaySettings &s)
{
  Settings = Stored = UnderlayChecked (s) ;
  HighContrast = IsHighContrast () ;
  Update () ;
}

UnderlaySettings UnderlayCurrent (void)
{
  return (Settings) ;
}

void UnderlayApply (const UnderlaySettings &s, bool Store)
{
  UnderlaySettings checked = UnderlayChecked (s) ;

  if (Store)
  {
    WriteUnderlayKeys (UnderlayChangedKeys (Stored, checked)) ;
    Stored = checked ;
  }
  if (UnderlaySameSettings (Settings, checked))
    return ;
  UnderlaySettings old = Settings ;
  Settings = checked ;
  HighContrast = IsHighContrast () ;
  Update () ;
  FollowRenderWindow (old) ;
}

void UnderlaySystemChanged (void)
{
  bool hc = IsHighContrast () ;
  if (hc == HighContrast)
    return ;
  HighContrast = hc ;
  Update () ;
  ShowKeptWindow () ;
}

void UnderlayRenderStarted (const char *Scene)
{
  // the job in hand; whose the picture is does not change until a picture of this render's replaces it
  Job.Id++ ;
  if (Job.Id == 0)
    Job.Id++ ;
  Job.Main = UnderlayFileKey (Scene) ;
  JobName = FilePart (Scene) ;
  Job.Changed.clear () ;
  Job.Running = true ;
  KeptBack = false ;
  // a file open with unsaved changes is read by the render as it is on disk: changed from the start
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
    if (i->Kind == upkEditor && !i->Key.empty () && SendMessage (i->Window, SCI_GETMODIFY, 0, 0) != 0)
      Job.Changed.insert (i->Key) ;
  Rendering = true ;
  FollowTimer () ;
}

void UnderlayRenderStopped (void)
{
  Rendering = false ;
  KillTheTimer () ;
  // the last picture (when the render drew one), then whose it is, with the files read taken once more while the job
  // still counts as running, so that the last ones join the picture
  if (AnyShown () || Peek.Window != NULL)
    Rebuild () ;
  UnderlayFollowOwner () ;
  Job.Running = false ;
  StatusUpdate () ;
}

void UnderlayPictureReplaced (void)
{
  if (AnyShown () || Peek.Window != NULL)
    Rebuild () ;
  UnderlayFollowOwner () ;
  StatusUpdate () ;
}

void UnderlayFollowOwner (void)
{
  // the generation of the picture shown: the copy held while a pane shows the picture (a new render's picture becomes
  // the owner's only once it has been copied), else the render window's as it is now
  FollowOwnerAt (PictureValid ? PictureGeneration : UnderlayPictureGeneration ()) ;
}

bool UnderlayHidesRenderWindow (void)
{
  return (Settings.HideRenderWindow != 0 && Settings.Panes != upOff && !HighContrast) ;
}

bool UnderlayPictureOnShow (void)
{
  std::set<std::string> read ;

  if (!AnyShown ())
    return (false) ;
  UnderlayReadFiles (&read) ;
  return (OnShow (read)) ;
}

void UnderlayKeptRenderWindowBack (void)
{
  KeptBack = true ;
}

void UnderlayRenderWindowShownOrHidden (void)
{
  KeptBack = false ;
}

void UnderlayStatusTick (void)
{
  StatusUpdate () ;
  UnderlayWindowTick () ;
}

UnderlaySight UnderlaySightNow (void)
{
  UnderlaySight sight ;
  const Pane *p = CurrentPane () ;

  sight.HighContrast = HighContrast ;
  sight.Chosen = Settings.Panes != upOff ;
  sight.Picture = PictureValid ;
  // (with the message pane alone chosen, it has the picture to itself, whatever file is in view)
  sight.FileOutside = p != NULL && p->Kind == upkEditor && !p->Member && (Settings.Panes & upEditor) != 0 ;
  sight.Limit = StrengthLimit () ;
  return (sight) ;
}

bool UnderlayHighContrast (void)
{
  return (HighContrast) ;
}

bool UnderlayTextArea (RECT *Area)
{
  const Pane *p = CurrentPane () ;
  UnderlayRect place ;

  if (p == NULL || !GetClientRect (p->Window, Area))
    return (false) ;
  if (p->Kind == upkEditor && EditUnderlayPlace (p->Window, &place))
    SetRect (Area, place.Left, place.Top, place.Right, place.Bottom) ;
  MapWindowPoints (p->Window, NULL, (POINT *) Area, 2) ;
  return (true) ;
}

void UnderlayShutdown (void)
{
  PeekEnd () ;
  KillTheTimer () ;
  KillMeasureTimer () ;
  for (std::list<Pane>::iterator i = Panes.begin () ; i != Panes.end () ; ++i)
    SetFunction (*i, false) ;
  Panes.clear () ;
  for (int kind = 0 ; kind < 2 ; kind++)
  {
    FreeImage (&Kinds [kind].Image) ;
    Kinds [kind].Shown = false ;
  }
  FreePicture () ;
  Job = UnderlayJob () ;
  Owner = UnderlayOwner () ;
  StatusShown = false ;
}

}
// end of namespace povwin
