// This work is licensed under the Creative Commons Attribution-ShareAlike 3.0 Unported License.
// To view a copy of this license, visit http://creativecommons.org/licenses/by-sa/3.0/ or send a
// letter to Creative Commons, 444 Castro Street, Suite 900, Mountain View, California, 94041, USA.

// Persistence Of Vision Raytracer sample file.
// By Claude (Anthropic), January 2027.

// A flight around a cluster of mirrored spheres, in real time.
// It shows two things of POV-Ray 3.8 at once: real-time raytracing (+RTR), and BSP, the new default bounding method.
//
// Open povray.ini in POV-Ray for Windows and press Run. It goes on until you press Stop. No camera of the computer is used.
//
// Each camera statement below is one picture of the flight; +KLA (clockless animation) steps through them, so the scene is
// parsed only once. To try on the command line of the toolbar, where it counts more than the INI file:
//   the older bounding method (how much slower does it fly?)     +BM1
//   820 spheres instead of 7,381 (the default is 4)              Declare=Depth=3
//   a larger picture                                             +W1280 +H720

#version 3.8;

global_settings { assumed_gamma 1.0 max_trace_level 4 }

#ifndef (Depth)  #declare Depth  = 4; #end
#ifndef (Frames) #declare Frames = 720; #end         // 12 seconds for one round at 60 pictures a second

#declare Steel = texture
{
  pigment { rgb <0.10, 0.11, 0.13> }
  finish { ambient 0 diffuse 0.5 specular 0.8 roughness 0.004 reflection { 0.55 } }
}
#declare Copper = texture
{
  pigment { rgb <0.60, 0.22, 0.08> }
  finish { ambient 0 diffuse 0.6 specular 0.6 roughness 0.006 reflection { 0.30 } }
}

// A sphere with nine smaller ones on it: six around its middle and three on top, each of which carries nine more.
#macro Flake (Level, Centre, Radius, Up)
  sphere { Centre, Radius texture { #if (mod (Level, 2) = 0) Steel #else Copper #end } }
  #if (Level > 0)
    #local Side = vnormalize (vcross (Up, (abs (Up.x) < 0.8 ? x : y)));
    #local I = 0;
    #while (I < 9)
      #local Turn = (I < 6 ? I * 60 : (I - 6) * 120 + 30);
      #local Rise = (I < 6 ? 0 : 54.74);
      #local Out = vaxis_rotate (Side, Up, Turn);
      #local Dir = vnormalize (Out * cos (radians (Rise)) + Up * sin (radians (Rise)));
      Flake (Level - 1, Centre + Dir * Radius * 4 / 3, Radius / 3, Dir)
      #local I = I + 1;
    #end
  #end
#end

Flake (Depth, <0, 1.5, 0>, 1, y)

plane
{
  y, 0
  pigment { checker rgb <0.80, 0.78, 0.72> rgb <0.13, 0.17, 0.24> scale 1.2 }
  finish { ambient 0 diffuse 0.8 reflection { 0.08 } }
}

sky_sphere
{
  pigment
  {
    gradient y
    color_map { [0.0 rgb <0.85, 0.80, 0.75>] [0.3 rgb <0.35, 0.52, 0.85>] [1.0 rgb <0.05, 0.10, 0.35>] }
  }
}

light_source { <-8, 12, -9> rgb 1.2 }
light_source { <9, 6, 4> rgb <0.30, 0.33, 0.45> shadowless }

#declare I = 0;
#while (I < Frames)
  #declare Angle = I * 360 / Frames;
  camera
  {
    location vrotate (<0, 2.6 + 1.2 * sin (radians (Angle * 2)), -5.4 + 1.3 * cos (radians (Angle * 3))>, y * Angle)
    look_at <0, 1.75, 0>
    right x * image_width / image_height
    angle 52
  }
  #declare I = I + 1;
#end
