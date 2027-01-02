// This work is licensed under the Creative Commons Attribution-ShareAlike 3.0 Unported License.
// To view a copy of this license, visit http://creativecommons.org/licenses/by-sa/3.0/ or send a
// letter to Creative Commons, 444 Castro Street, Suite 900, Mountain View, California, 94041, USA.

// Persistence Of Vision Raytracer sample file.
// Afterglow Live, made for POV-Ray by Codex (OpenAI), December 2026; prepared for the sample scenes by Claude (Anthropic), January 2027.
// The pictures afterglow-lake.hdr and afterglow-face.png belong to this scene, and have the same license. POV-Ray rendered both.

// AFTERGLOW LIVE: a mirror at the lake, in real time, with you in it.
//
// Press Run. POV-Ray asks whether this scene may use your camera; after a yes you see yourself in the large silver sphere. It goes on
// until you press Stop.
//
// The file povray.ini in this folder makes that work: it switches real-time rendering on and sets the size of the picture, and POV-Ray
// for Windows uses it by itself when you run this scene. You can also open povray.ini and run that. Without it the scene stops with a message.
// No camera, or you don't want to use it? Add  Declare=Live=0  to the command line: a still picture of a face takes its place.
//
// The lake is a stored picture with high dynamic range: on an HDR screen the sun is brighter than white. The large sphere and what it
// reflects are traced anew for every picture. afterglow-input.inc has the settings for your picture: turned round, larger, brighter.
#version 3.8;

#ifndef (Live)
  #error "This scene needs real-time rendering: open povray.ini in its folder and press Run."
#end
#if (Live)
  #debug "\nThis scene uses your camera. No camera, or you don't want to use it? Add  Declare=Live=0  to the command line.\n\n"
#end

global_settings { assumed_gamma 1.0 ambient_light rgb 0 max_trace_level 4 adc_bailout .001 }

#declare Eye = <0,1.103,-10>;
#declare Fwd = vnormalize(<0,.0043,1>);
#declare Top = vcross(Fwd,x);
#declare C = <2.15,1.238,0>;
#declare R = 1.257;
#include "afterglow-input.inc"

// The stored picture has an 8:3 view. A narrower window pans towards the silver.
// Limit the field of view so no ray can run off the radiance map.
#ifndef (FocusView) #declare FocusView=0; #end
#declare W = 2*tan(radians(56/2));
#declare H = W*3/8;
#declare Aspect = image_width/image_height;
#declare Span = min(W,Aspect*select(FocusView-.5,H,.302));
#declare Yaw = atan(min(.215,max(0,(W-Span)/2)));
#declare ViewW = min(Span,2*tan(atan(W/2)-Yaw),
                      Aspect*H*cos(Yaw)/(1+H*Aspect*sin(Yaw)/2));
camera {
    location Eye
    direction Fwd*cos(Yaw)+x*sin(Yaw)
    right ViewW*(x*cos(Yaw)-Fwd*sin(Yaw))
    up Top*ViewW/Aspect
}

plane { z,0
    pigment { image_map { hdr "afterglow-lake.hdr" interpolate 2 } translate <-.5,-.5,0> }
    finish { ambient 0 diffuse 0 emission 1 }
    #local Px=x*W*26; #local Py=Top*H*26; #local Po=Eye+Fwd*26;
    Axes(Px,Py,Fwd,Po)
    no_shadow no_reflection
}

// Only a reflected ray sees this sphere, twice the radius of the mirror.
sphere { 0,2
    pigment { ViewFeed }
    finish { ambient 0 diffuse 0 emission Gain }
    transform { FaceFrame }
    no_image no_shadow
}

// A clear edge lets the distant ridge and the thin sunlit rim show through.
#macro Silver(P)
  texture {
    pigment { rgbt <0,0,0,1-P> }
    finish { ambient 0 diffuse 0 emission 0 reflection P*<.94,.986,1> }
  }
#end
#declare CentreSilver=Silver(Strength)
#declare HalfSilver=Silver(Strength*.5)
#declare ClearSilver=Silver(0)
sphere { 0,1
    clipped_by { plane { -z,-.55 } }
    texture {
        function { x*x+(y-.06)*(y-.06)*.88 }
        texture_map {
            [.100 CentreSilver]
            [.278 HalfSilver]
            [.516 ClearSilver]
        }
    }
    transform { FaceFrame }
    no_reflection no_shadow
}
