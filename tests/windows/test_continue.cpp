//******************************************************************************
///
/// @file tests/windows/test_continue.cpp
///
/// Tests of windows/pvcontinue.cpp: whether what an earlier render has left of a
/// picture belongs to the picture that is to be rendered, and what is said about it.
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

#include <algorithm>
#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

// the first blocks of a picture of this size, in the order in which they are rendered
std::vector<StateBlock> Rendered (int Count, int Width, int Height, int BlockSize)
{
  const int   columns = (Width + BlockSize - 1) / BlockSize ;
  std::vector<StateBlock> blocks ;

  for (int i = 0 ; i < Count ; i++)
  {
    const int left = i % columns * BlockSize ;
    const int top = i / columns * BlockSize ;
    StateBlock b = { i, left, top, std::min (left + BlockSize, Width) - 1, std::min (top + BlockSize, Height) - 1 } ;
    blocks.push_back (b) ;
  }
  return (blocks) ;
}

PictureLeft Left (const std::vector<StateBlock>& Blocks, int Width, int Height, int BlockSize, int *Percent = NULL)
{
  int         percent = -2 ;
  PictureLeft left = BlocksLeft (Blocks, Width, Height, BlockSize, percent) ;

  if (Percent != NULL)
    *Percent = percent ;
  return (left) ;
}

ContinueFacts Facts (PictureLeft Left, int Percent = -1, int Pictures = 1, int Finished = 0, const char *Name = "read.png")
{
  ContinueFacts f ;

  f.Pictures = Pictures ;
  f.Finished = Finished ;
  f.Name = Name ;
  f.Left = Left ;
  f.Percent = Percent ;
  f.Width = 320 ;
  f.Height = 240 ;
  f.BegunWidth = 0 ;
  f.BegunHeight = 0 ;
  f.Commands = false ;
  return (f) ;
}

}

TEST_GROUP (ContinueBlocks)
{
  int         percent ;

  // 320 x 240 has 10 x 8 blocks, and those of the last row are half as high
  CHECK_EQ ((int) Left (Rendered (40, 320, 240, 32), 320, 240, 32, &percent), (int) plPart) ;
  CHECK_EQ (percent, 50) ;
  CHECK_EQ ((int) Left (Rendered (80, 320, 240, 32), 320, 240, 32, &percent), (int) plPart) ;
  CHECK_EQ (percent, 100) ;
  CHECK_EQ ((int) Left (Rendered (1, 320, 240, 32), 320, 240, 32, &percent), (int) plPart) ;
  CHECK_EQ (percent, 1) ;

  // several threads finish blocks in another order than they begin them
  std::vector<StateBlock> mixed = Rendered (30, 800, 600, 32) ;
  std::reverse (mixed.begin (), mixed.end ()) ;
  mixed.erase (mixed.begin () + 7) ;
  CHECK_EQ ((int) Left (mixed, 800, 600, 32), (int) plPart) ;

  // no block, or none that is complete
  CHECK_EQ ((int) Left (std::vector<StateBlock> (), 320, 240, 32), (int) plNothing) ;
  std::vector<StateBlock> begun = Rendered (1, 320, 240, 32) ;
  begun [0].Number = -1 ;
  CHECK_EQ ((int) Left (begun, 320, 240, 32), (int) plNothing) ;
}

// a part of a picture of another size would give a wrong picture, whether that one was larger or smaller
TEST_GROUP (ContinueOtherSize)
{
  CHECK_EQ ((int) Left (Rendered (200, 800, 600, 32), 320, 240, 32), (int) plOther) ;
  CHECK_EQ ((int) Left (Rendered (60, 320, 240, 32), 800, 600, 32), (int) plOther) ;
  // the same number of blocks in a row, but the last of them is wider
  CHECK_EQ ((int) Left (Rendered (22, 330, 240, 32), 340, 240, 32), (int) plOther) ;
  CHECK_EQ ((int) Left (Rendered (80, 320, 240, 32), 320, 250, 32), (int) plOther) ;
  // blocks of another size
  CHECK_EQ ((int) Left (Rendered (20, 320, 240, 32), 320, 240, 16), (int) plOther) ;
  // an area of the picture
  std::vector<StateBlock> area = Rendered (6, 96, 64, 32) ;
  for (StateBlock& b : area)
  {
    b.Left += 40 ;
    b.Right += 40 ;
  }
  CHECK_EQ ((int) Left (area, 320, 240, 32), (int) plOther) ;

  // what the blocks cannot tell: the first row of a small picture has its blocks where the first ones of a larger picture are
  CHECK_EQ ((int) Left (Rendered (10, 320, 240, 32), 800, 600, 32), (int) plPart) ;
}

// where a block belongs is not known when the render has an order of its own, or an area: only that it must be in the picture
TEST_GROUP (ContinueOtherOrder)
{
  int         percent ;
  std::vector<StateBlock> area = Rendered (6, 96, 64, 32) ;

  for (StateBlock& b : area)
  {
    b.Left += 40 ;
    b.Right += 40 ;
  }
  CHECK_EQ ((int) Left (area, 320, 240, 0, &percent), (int) plPart) ;
  CHECK_EQ (percent, -1) ;
  CHECK_EQ ((int) Left (area, 130, 240, 0), (int) plOther) ;
  CHECK_EQ ((int) Left (area, 320, 50, 0), (int) plOther) ;

  // blocks of which the file gives the single pixels only
  std::vector<StateBlock> pixels ;
  for (int i = 0 ; i < 40 ; i++)
  {
    StateBlock b = { i, -1, -1, -1, -1 } ;
    pixels.push_back (b) ;
  }
  CHECK_EQ ((int) Left (pixels, 320, 240, 32, &percent), (int) plPart) ;
  CHECK_EQ (percent, 50) ;
  CHECK_EQ ((int) Left (pixels, 160, 120, 32), (int) plOther) ;
}

TEST_GROUP (ContinueText)
{
  CHECK_EQ (ContinueText (Facts (plPart, 43)), std::string ("Going on with the unfinished render of \"read.png\": 43% of the picture is there.")) ;
  CHECK_EQ (ContinueText (Facts (plPart, 0)), std::string ("Going on with the unfinished render of \"read.png\".")) ;
  CHECK_EQ (ContinueText (Facts (plPart)), std::string ("Going on with the unfinished render of \"read.png\".")) ;
  CHECK_EQ (ContinueText (Facts (plNothing)), std::string ("There is no unfinished render of \"read.png\", so it starts from the beginning.")) ;
  CHECK_EQ (ContinueText (Facts (plOther)), std::string (
    "Not rendered: the unfinished render of \"read.png\" had another size than 320 x 240 or another block size (+BS), or was for a part of the picture only. Choose the "
    "settings it had and try again, or start from the beginning with Render > Start Rendering.")) ;
  CHECK_EQ (ContinueText (Facts (plWhole, -1, 1, 1)), std::string (
    "Not rendered: \"read.png\" is finished, so there is nothing to go on with. Render > Start Rendering renders it again.")) ;
}

// The file says how large its picture is. Then the message can name that size, or leaves the size out if it is something else that differs.
TEST_GROUP (ContinueSizeText)
{
  const std::string again = " and try again, or start from the beginning with Render > Start Rendering." ;
  const std::string off = " and try again. To start from the beginning, turn off \"Continue a picture that was not finished\" in Render > Picture Settings (the option +C)." ;
  const std::string another = "Not rendered: the unfinished render of \"read.png\" had another block size (+BS), or was for a part of the picture only. Choose the settings it had" ;
  ContinueFacts f = Facts (plOther) ;

  f.BegunWidth = 640 ;
  f.BegunHeight = 480 ;
  CHECK_EQ (ContinueText (f), "Not rendered: the unfinished render of \"read.png\" had a size of 640 x 480, not 320 x 240. Choose that size" + again) ;
  CHECK_EQ (ContinueText (f, true), "Not rendered: the unfinished render of \"read.png\" had a size of 640 x 480, not 320 x 240. Choose that size" + off) ;
  f.BegunWidth = 320 ;
  f.BegunHeight = 200 ;
  CHECK_EQ (ContinueText (f), "Not rendered: the unfinished render of \"read.png\" had a size of 320 x 200, not 320 x 240. Choose that size" + again) ;
  f.BegunWidth = 300 ;
  f.BegunHeight = 240 ;
  CHECK_EQ (ContinueText (f), "Not rendered: the unfinished render of \"read.png\" had a size of 300 x 240, not 320 x 240. Choose that size" + again) ;
  CHECK (!ToContinue (f)) ;

  f.BegunWidth = 320 ;
  CHECK_EQ (ContinueText (f), another + again) ;
  CHECK_EQ (ContinueText (f, true), another + off) ;

  // it says nothing about a picture that can be gone on with
  f.Left = plPart ;
  CHECK_EQ (ContinueText (f), ContinueText (Facts (plPart))) ;
}

TEST_GROUP (ContinueAnimationText)
{
  CHECK_EQ (ContinueText (Facts (plNothing, -1, 100, 36, "read037.png")), std::string (
    "The first 36 of the 100 pictures of this animation are finished: going on with \"read037.png\".")) ;
  CHECK_EQ (ContinueText (Facts (plPart, 20, 100, 36, "read037.png")), std::string (
    "The first 36 of the 100 pictures of this animation are finished: going on with \"read037.png\".")) ;
  CHECK_EQ (ContinueText (Facts (plNothing, -1, 100, 1, "read002.png")), std::string (
    "The first of the 100 pictures of this animation is finished: going on with \"read002.png\".")) ;
  CHECK_EQ (ContinueText (Facts (plNothing, -1, 100, 0, "read001.png")), std::string (
    "There is no unfinished render of this animation, so it starts from the beginning.")) ;
  CHECK_EQ (ContinueText (Facts (plPart, 20, 100, 0, "read001.png")), std::string (
    "Going on with the unfinished render of \"read001.png\": 20% of the picture is there.")) ;
  CHECK_EQ (ContinueText (Facts (plWhole, -1, 100, 100, "read100.png")), std::string (
    "Not rendered: all 100 pictures of this animation are finished, so there is nothing to go on with. Render > Start Rendering renders them again.")) ;
}

// The options of the render say that it goes on (+C), and so they do for the next one: Start Rendering would not begin it again.
TEST_GROUP (ContinueByOptionText)
{
  CHECK_EQ (ContinueText (Facts (plPart, 43), true), std::string ("Going on with the unfinished render of \"read.png\": 43% of the picture is there.")) ;
  CHECK_EQ (ContinueText (Facts (plNothing), true), std::string ("There is no unfinished render of \"read.png\", so it starts from the beginning.")) ;
  CHECK_EQ (ContinueText (Facts (plOther), true), std::string (
    "Not rendered: the unfinished render of \"read.png\" had another size than 320 x 240 or another block size (+BS), or was for a part of the picture only. Choose the "
    "settings it had and try again. To start from the beginning, turn off \"Continue a picture that was not finished\" in Render > Picture Settings (the option +C).")) ;
  CHECK_EQ (ContinueText (Facts (plWhole, -1, 1, 1), true), std::string (
    "Not rendered: \"read.png\" is finished, so there is nothing to go on with. To render it again, "
    "turn off \"Continue a picture that was not finished\" in Render > Picture Settings (the option +C).")) ;
  CHECK_EQ (ContinueText (Facts (plWhole, -1, 100, 100, "read100.png"), true), std::string (
    "Not rendered: all 100 pictures of this animation are finished, so there is nothing to go on with. To render them again, "
    "turn off \"Continue a picture that was not finished\" in Render > Picture Settings (the option +C).")) ;
}

TEST_GROUP (ContinueOrNot)
{
  CHECK (ToContinue (Facts (plPart, 43))) ;
  CHECK (ToContinue (Facts (plNothing))) ;
  CHECK (!ToContinue (Facts (plOther))) ;
  CHECK (!ToContinue (Facts (plWhole, -1, 1, 1))) ;
  CHECK (ToContinue (Facts (plNothing, -1, 100, 36))) ;
  CHECK (!ToContinue (Facts (plOther, -1, 100, 36))) ;
}

// The render has commands, one that makes a film of the pictures for instance. The engine passes over the finished pictures and runs them.
TEST_GROUP (ContinueForCommands)
{
  ContinueFacts f = Facts (plWhole, -1, 100, 100, "read100.png") ;

  f.Commands = true ;
  CHECK (ToContinue (f)) ;
  for (bool byOption : { false, true })
    CHECK_EQ (ContinueText (f, byOption), std::string (
      "All 100 pictures of this animation are finished, so nothing is rendered: only the commands of this render are run.")) ;
  f = Facts (plWhole, -1, 1, 1) ;
  f.Commands = true ;
  CHECK (ToContinue (f)) ;
  CHECK_EQ (ContinueText (f, true), std::string ("\"read.png\" is finished, so nothing is rendered: only the commands of this render are run.")) ;

  // they do not make a part of another picture fit
  f = Facts (plOther, -1, 100, 36) ;
  const std::string refused = ContinueText (f, true) ;
  f.Commands = true ;
  CHECK (!ToContinue (f)) ;
  CHECK_EQ (ContinueText (f, true), refused) ;
  // and change nothing while there is something to render
  f = Facts (plPart, 43) ;
  f.Commands = true ;
  CHECK (ToContinue (f)) ;
  CHECK_EQ (ContinueText (f), ContinueText (Facts (plPart, 43))) ;
}
