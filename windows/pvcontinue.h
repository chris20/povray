//******************************************************************************
///
/// @file windows/pvcontinue.h
///
/// Continue an Unfinished Render: what an earlier render has left of a picture, and
/// what the user is told about it.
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

#ifndef POVRAY_WINDOWS_PVCONTINUE_H
#define POVRAY_WINDOWS_PVCONTINUE_H

#include <string>
#include <vector>

// While the engine renders a picture it keeps the finished blocks of it in a file beside the picture (*.pov-state), and with
// the option +C it goes on with that file. It says nothing about it, also when there is no such file, and that the file belongs
// to another picture it says only when the scene has been parsed. So the program looks into the file before it starts the
// render: it can then say at once what is going to happen.

class POVMS_Object ;

namespace povwin
{

// one block of a picture, as the file gives it
struct StateBlock
{
  int           Number ;        // its place in the order in which the blocks are rendered; -1: it is not complete, and is rendered again
  int           Left ;          // its corners; -1: the file has the single pixels instead
  int           Top ;
  int           Right ;
  int           Bottom ;
} ;

enum PictureLeft
{
  plNothing,                    // nothing: the picture is rendered from the beginning
  plPart,                       // a part of it, with which the engine goes on
  plOther,                      // a part of a picture that has another size or other blocks, or was rendered in part only
  plWhole                       // all of it, so that nothing is left to render
} ;

struct ContinueFacts
{
  int           Pictures ;      // that the render makes: one, or the frames of an animation
  int           Finished ;      // how many of them are there, before the first that is not
  std::string   Name ;          // of that one, without its folder
  PictureLeft   Left ;          // what is there of it
  int           Percent ;       // how much of it is there; -1: not known
  int           Width ;         // the size that the render has
  int           Height ;
  int           BegunWidth ;    // the size that the unfinished one has; 0: its file does not say (versions before 3.8.0-beta.3)
  int           BegunHeight ;
  bool          Commands ;      // it has commands (Post_Scene_Command, say) that the engine runs even if every picture is finished
} ;

// What the blocks of a file are, for a render of this size. BlockSize is 0 when the render has an order of its own, or is for an
// area of the picture: where a block belongs is not known then, only that it has to lie in the picture.
PictureLeft BlocksLeft (const std::vector<StateBlock>& Blocks, int Width, int Height, int BlockSize, int& Percent) ;

bool ToContinue (const ContinueFacts& Facts) ;                                    // there is something to do, and it can be done

// What happens, for the message pane. ByOption: the options of the render say that it goes on (+C, a box in Picture Settings), and so they
// do for the next one; otherwise it does so for this once, with the command of the menu.
std::string ContinueText (const ContinueFacts& Facts, bool ByOption = false) ;

// Looks for what is left of the picture, or of the animation, that a render with these options makes (pvcontinuefile.cpp).
ContinueFacts FindUnfinished (POVMS_Object& Options) ;

}

#endif
