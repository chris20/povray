//******************************************************************************
///
/// @file tests/windows/test_renderpos.cpp
///
/// Tests of the render window's placement in windows/renderpos.h.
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

#include "renderpos.h"

#include "check.h"

using namespace povwin ;

// OverlapArea is the area two rectangles share (right and bottom exclusive), 0 when they do not overlap.
TEST_GROUP (RenderPosSmoke)
{
  RECT a = { 0, 0, 100, 100 } ;
  RECT b = { 50, 50, 150, 150 } ;
  RECT c = { 100, 0, 200, 100 } ;         // touches a along x = 100
  CHECK_EQ (OverlapArea (a, b), 2500) ;
  CHECK_EQ (OverlapArea (a, c), 0) ;
}
