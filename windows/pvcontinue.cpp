//******************************************************************************
///
/// @file windows/pvcontinue.cpp
///
/// Continue an Unfinished Render: whether what is left of a picture belongs to the
/// one that is to be rendered, and what the user is told. No window and nothing of
/// the engine, so that the tests can use it; pvcontinuefile.cpp reads the file.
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

#include "pvcontinue.h"

#include "pvcommands.h"
#include "resource.h"

#include <algorithm>

namespace povwin
{

PictureLeft BlocksLeft (const std::vector<StateBlock>& Blocks, int Width, int Height, int BlockSize, int& Percent)
{
  const int     columns = BlockSize > 0 ? (Width + BlockSize - 1) / BlockSize : 0 ;
  const int     rows = BlockSize > 0 ? (Height + BlockSize - 1) / BlockSize : 0 ;
  int           complete = 0 ;

  Percent = -1 ;
  for (const StateBlock& b : Blocks)
  {
    if (b.Right >= Width || b.Bottom >= Height)
      return (plOther) ;
    if (b.Number < 0)
      continue ;
    complete++ ;
    if (BlockSize <= 0)
      continue ;
    if (b.Number / columns >= rows)
      return (plOther) ;
    const int   left = b.Number % columns * BlockSize ;
    const int   top = b.Number / columns * BlockSize ;
    if (b.Left >= 0 && (b.Left != left || b.Top != top || b.Right != std::min (left + BlockSize, Width) - 1 || b.Bottom != std::min (top + BlockSize, Height) - 1))
      return (plOther) ;
  }
  if (complete == 0)
    return (plNothing) ;
  if (BlockSize > 0)
    Percent = int (100.0 * complete / columns / rows) ;
  return (plPart) ;
}

bool ToContinue (const ContinueFacts& Facts)
{
  return (Facts.Finished < Facts.Pictures ? Facts.Left != plOther : Facts.Commands) ;
}

std::string ContinueText (const ContinueFacts& Facts, bool ByOption)
{
  const std::string     name = "\"" + Facts.Name + "\"" ;
  const std::string     pictures = std::to_string (Facts.Pictures) + " pictures of this animation" ;
  const std::string     turnOff = "turn off \"Continue a picture that was not finished\" in " + CommandPath (CM_COMMANDLINE) + " (the option +C)." ;
  const bool            animation = Facts.Pictures > 1 ;
  const std::string     them = animation ? "them" : "it" ;

  if (Facts.Finished >= Facts.Pictures && Facts.Commands)
    return ((animation ? "All " + pictures + " are" : name + " is") + " finished, so nothing is rendered: only the commands of this render are run.") ;
  if (Facts.Finished >= Facts.Pictures)
    return ("Not rendered: " + (animation ? "all " + pictures + " are" : name + " is") + " finished, so there is nothing to go on with. " +
            (ByOption ? "To render " + them + " again, " + turnOff : CommandPath (CM_STARTRENDER) + " renders " + them + " again.")) ;
  if (Facts.Left == plOther)
  {
    const std::string   size = std::to_string (Facts.Width) + " x " + std::to_string (Facts.Height) ;
    const bool          known = Facts.BegunWidth > 0 ;
    const bool          other = known && (Facts.BegunWidth != Facts.Width || Facts.BegunHeight != Facts.Height) ;
    const std::string   what = other ? "a size of " + std::to_string (Facts.BegunWidth) + " x " + std::to_string (Facts.BegunHeight) + ", not " + size :
                               (known ? "" : "another size than " + size + " or ") + "another block size (+BS), or was for a part of the picture only" ;

    return ("Not rendered: the unfinished render of " + name + " had " + what + ". Choose " + (other ? "that size" : "the settings it had") + " and try again" +
            (ByOption ? ". To start from the beginning, " + turnOff : ", or start from the beginning with " + CommandPath (CM_STARTRENDER) + ".")) ;
  }
  if (Facts.Finished > 0)
    return ("The first " + (Facts.Finished > 1 ? std::to_string (Facts.Finished) + " " : std::string ()) + "of the " + pictures +
            (Facts.Finished > 1 ? " are" : " is") + " finished: going on with " + name + ".") ;
  if (Facts.Left == plPart)
    return ("Going on with the unfinished render of " + name + (Facts.Percent > 0 ? ": " + std::to_string (Facts.Percent) + "% of the picture is there." : ".")) ;
  return ("There is no unfinished render of " + (animation ? "this animation" : name) + ", so it starts from the beginning.") ;
}

}
