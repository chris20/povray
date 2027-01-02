// This work is licensed under the Creative Commons Attribution-ShareAlike 3.0 Unported License.
// To view a copy of this license, visit http://creativecommons.org/licenses/by-sa/3.0/ or send a
// letter to Creative Commons, 444 Castro Street, Suite 900, Mountain View, California, 94041, USA.

// Persistence Of Vision Raytracer sample file.
// Part of Afterglow Live, made for POV-Ray by Codex (OpenAI), December 2026; see afterglow.pov.

// AFTERGLOW LIVE: the picture of the camera, and where the sphere reflects it
//
//   Live      1: your camera; 0: the still picture Picture
//   Flip      1: as in a mirror, your right hand is on the right; 0: as other people see you, and writing can be read
//   Zoom      larger than 1.11: your picture is larger
//   Strength  how strongly the sphere shows your picture, 0 to 1
//   Gain      how bright your picture is
//   CentreU, CentreV   the point of your picture that is in the middle, 0 to 1 from its lower left corner
// Change them here, or on the command line, for example  Declare=Flip=0 . A change counts from the next start of the render.
//
// Set Eye, C and R to the viewpoint, centre of the mirror and mirror radius.
// Live=0 reads a PNG. Live=1 requests the single user-selected video source.
#ifndef (Live)       #declare Live = 0;                    #end
#ifndef (Picture)    #declare Picture = "afterglow-face.png";    #end
#ifndef (Flip)       #declare Flip = 1;                    #end
#ifndef (Zoom)       #declare Zoom = 1.11;                 #end
#ifndef (Strength)   #declare Strength = .89;              #end
#ifndef (Gain)       #declare Gain = 1.10;                 #end
#ifndef (CentreU)    #declare CentreU = .50;               #end
#ifndef (CentreV)    #declare CentreV = .515;              #end
#ifndef (Capture)    #declare Capture = ":vidcap:";        #end
// For example, set Capture to ":vidcap:width=640:height=480:skip-initial=10".
// Leave out the dimensions to let the driver negotiate a size.

#macro Axes(A, B, D, O)
  matrix <A.x,A.y,A.z, B.x,B.y,B.z, D.x,D.y,D.z, O.x,O.y,O.z>
#end
#declare InputPicture = pigment {
    image_map {
        #if (Live)
            sys Capture    // no camera? Add  Declare=Live=0  to the command line
        #else
            png Picture
        #end
        interpolate 2 once
    }
}
#declare Pixels = max_extent(InputPicture);
#declare Shape = Pixels.x / Pixels.y;

// The principal ray returns towards the eye. Build the screen in that basis,
// with the centre of the image facing the silver, even in an off-axis view.
#declare Front = vnormalize(Eye-C);
#declare Across = vnormalize(vcross(Front,y));
#declare Upwards = vcross(Across,Front);
#declare FaceFrame = transform { scale R Axes(Across,Upwards,Front,C) }

// The projected disc is 4 mirror radii across. Keep the image edges outside
// that disc when the user reframes the face or tries a portrait-shaped source.
#declare SizeY = max(4.5*Zoom,4.04,4.04/Shape);
#declare SizeX = SizeY*Shape;
#declare Turn = select(Flip-.5,1,-1);
#declare U0 = min(1-2.02/SizeX,max(2.02/SizeX,CentreU));
#declare V0 = min(1-2.02/SizeY,max(2.02/SizeY,CentreV));
#declare ViewFeed = pigment {
    InputPicture
    translate <-U0,-V0,0>
    scale <SizeX*Turn,SizeY,1>
}
#declare Strength = min(1,max(0,Strength));
