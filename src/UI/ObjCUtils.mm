//
//  ObjCUtils.cpp
//  SceneryTools_xcode6
//
//  Created by Ben Supnik on 12/1/15.
//
//

#include "ObjCUtils.h"
#import <AppKit/AppKit.h>

#ifdef __cplusplus
extern "C" {
#endif

float get_retina_backing(void)
{
	return [[NSScreen screens] objectAtIndex:0].backingScaleFactor;
}

#ifdef __cplusplus
}
#endif
