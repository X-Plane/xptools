/*
 * Copyright (c) 2004, Laminar Research.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */
#include "PlatformUtils.h"
#include <string.h>
#import <AppKit/AppKit.h>
#import <Cocoa/Cocoa.h>

extern "C" void InitMacAppKit()
{
    [NSApplication sharedApplication];
}

string GetApplicationPath()
{
	NSBundle * bundle = [NSBundle mainBundle];
	NSString * path = [bundle bundlePath];
	
	return string([path UTF8String]);
}

string GetCacheFolder()
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];	
	NSFileManager * fmgr = [NSFileManager defaultManager];	
	NSURL * dir = [fmgr URLForDirectory:NSCachesDirectory inDomain:NSUserDomainMask appropriateForURL:nil create:YES error:nil];

	string ret([[dir path] UTF8String]);
	ret += DIR_STR;

	[pool release];
	
	return ret;


/*		FSRef	ref;
	OSErr	err = FSFindFolder(kOnAppropriateDisk,kCachedDataFolderType,TRUE, &ref);
	if (err != noErr) return false;

	char	buf[1024];
	err = FSRefMakePath(&ref, (UInt8*) buf, sizeof(buf));
	if (err != noErr) return false;
	strncpy(temp_path,buf,sz);
	return temp_path;
*/	
}

// Qt makes the prompt the title of the panel. macOS shows that in a save panel, but not in an open panel.
void	SetOpenPanelMessage(const char * inPrompt)
{
	NSString * prompt = [NSString stringWithUTF8String:inPrompt];
	for (NSWindow * w in [NSApp windows])
		if ([w isKindOfClass:[NSOpenPanel class]] && [w delegate] && [[w title] isEqualToString:prompt])		// Qt takes the delegate from a closed one
			[(NSOpenPanel *) w setMessage:prompt];
}
