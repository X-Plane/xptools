/*
 * Copyright (c) 2007, Laminar Research.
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

#include "WED_UndoMgr.h"
#include "WED_Archive.h"
#include "WED_UndoLayer.h"
#include "WED_Select.h"
#include "AssertUtils.h"
#include "WED_Messages.h"
#include "PlatformUtils.h"

#include <iterator>

// UNDO STACK ORDER IS:

// CHRONOLOGICAL FROM BEGIN TO END
// So...the last op DONE is in undo.back()
// The first op UNDONE is redo.front()

#define WARN_IF_LESS_LEVEL	10
#define MAX_UNDO_LEVELS 100   // now that WED is 64 bits - there is a LOT of virtual memory to keep this stuff around ...
                              // tested a large scenery (900 apts on US east coast, 1.2 Million items, 1 GB memory usage) and moved 
										// the whole thing 10x - that is barely 200MB of undo buffer. No need to keep track of its size for now.

WED_UndoMgr::WED_UndoMgr(WED_Archive * inArchive, WED_UndoFatalErrorHandler * panic_handler) 
	: mCommand(NULL), mArchive(inArchive), mPanicHandler(panic_handler), mUndoSinceMark(-1), mEvents(0), mCommitted(-1)
{
}

WED_UndoMgr::~WED_UndoMgr()
{
	DebugAssert(mCommand == NULL);
	if (mCommand) delete mCommand;
	mCommand = NULL;
	PurgeUndo();
	PurgeRedo();
}

static const char * trim_file(const char * p)
{
	const char * ret = p;
	while(*p)
	{
		if(*p == '\\' || *p == ':' || *p == '/')
			ret = p+1;
		++p;
	}
	return ret;
}

void	WED_UndoMgr::__StartCommand(const string& inName, const char * file, int line)
{
	++mEvents;
	while(mUndo.size() > MAX_UNDO_LEVELS)
	{
		delete mUndo.front();
		mUndo.pop_front();
	}
	
	// This is the asset case that often burns us: a command is started WHILE another command is going on.  This happens due to
	// either bad UI code or unknown weird shit from the window mgr.
	if (mCommand != NULL)
	{
		if (mPanicHandler) 
		{
			// If we have a panic handler, abort the old cmd, don't start the new one. 
			mArchive->SetUndo(NULL);
			mArchive->SetUndo(UNDO_DISCARD);
			mCommand->Execute();
			// Now when we call panic, the previous unfinished cmd is backed out and we are in the last sane state.  The user loses the
			// TWO half-done cmds that clashed, and that's it.
			mPanicHandler->Panic();
		}
		AssertPrintf("Command %s (%s:%d) started while command %s (%s:%d) still active.",inName.c_str(), trim_file(file), line, mCommand->GetName().c_str(), trim_file(mCommand->GetFile()), mCommand->GetLine());
	}
	mCommand = new WED_UndoLayer(mArchive, inName, file, line);
	mArchive->SetUndo(mCommand);
}

void	WED_UndoMgr::CommitCommand(void)
{
	Assert(mCommand != NULL);
	mArchive->SetUndo(NULL);
	if (mCommand->Empty())
	{
		// Counted as a change, as some edits bypass us, but there is no step for it. So the count can't lead back to 0 any more.
		mArchive->mSavedGone = true;
		delete mCommand;
		mCommand = NULL;
		mArchive->BroadcastMessage(msg_ArchiveChangedEphemerally, wed_Change_Any);		// for who waits for the end of a command: there is no other message
		return;
	}
	PurgeRedo();
	mUndo.push_back(mCommand);
	int change_mask = mCommand->GetChangeMask();
	mCommand = NULL;
	const int now = ++mEvents;
	mArchive->BroadcastMessage(msg_ArchiveChanged,change_mask);
	if (mUndoSinceMark >= 0)  mUndoSinceMark++;
	mCommitted = now;						// a listener can have made a step of its own: then this isn't mEvents any more
}

void	WED_UndoMgr::JoinWalk(void)
{
	if (mCommitted != mEvents || mUndo.empty()) return;
	WED_UndoLayer * newest = mUndo.back();
	newest->SetWalk(true);

	if (mUndo.size() < 2) return;
	const WED_UndoLayer * before = *std::prev(mUndo.end(), 2);
	const int selection = newest->GetOnlyChanged(WED_Select::sClass);
	if (!before->IsWalk() || !selection || before->GetOnlyChanged(WED_Select::sClass) != selection || before->GetName() != newest->GetName()) return;

	// What was between the two is what was saved, or what UndoToMark goes back to. Undo must be able to stop there.
	if ((mArchive->mOpCount == 1 && !mArchive->mSavedGone) || mUndoSinceMark == 1) return;

	mUndo.pop_back();						// the one before has the selection from before the walk
	delete newest;
	mArchive->mOpCount--;
	if (mUndoSinceMark > 0) mUndoSinceMark--;
}

void	WED_UndoMgr::AbortCommand(void)
{
	mArchive->SetUndo(NULL);
	mArchive->SetUndo(UNDO_DISCARD);
	Assert(mCommand != NULL);
	mCommand->Execute();
	delete mCommand;
	mCommand = NULL;
	mArchive->SetUndo(NULL);
	mArchive->BroadcastMessage(msg_ArchiveChangedEphemerally, wed_Change_Any);		// views may have drawn what is taken back now
}

bool	WED_UndoMgr::HasUndo(void) const
{
	return !mUndo.empty();
}

void	WED_UndoMgr::MarkUndo(void)
{
	mUndoSinceMark = 0;
}

bool	WED_UndoMgr::UndoToMark(void)
{
	if (mUndoSinceMark < 0)
	{
		LOG_MSG("I/Undo UndoToMark fail for no mark set");
		return true;
	}

	while (mUndoSinceMark > 0)
	{
		if (mUndo.empty())
		{
			LOG_MSG("I/Undo hit end of buffer before hitting mark, %d ops not undone", mUndoSinceMark);
			mUndoSinceMark = -1;
			return true;
		}
		Undo();
	}
	mUndoSinceMark = -1;
	return false;
}

bool	WED_UndoMgr::HasRedo(void) const
{
	return !mRedo.empty();
}

string	WED_UndoMgr::GetUndoName(void) const
{
	DebugAssert(!mUndo.empty());
	return "&Undo " + mUndo.back()->GetName();
}

string	WED_UndoMgr::GetRedoName(void) const
{
	DebugAssert(!mRedo.empty());
	return "&Redo " + mRedo.front()->GetName();
}

void	WED_UndoMgr::GetUndoNames(vector<string>& out_names) const
{
	out_names.clear();
	for(LayerList::const_reverse_iterator l = mUndo.rbegin(); l != mUndo.rend(); ++l)
		out_names.push_back((*l)->GetName());
}

void	WED_UndoMgr::GetRedoNames(vector<string>& out_names) const
{
	out_names.clear();
	for(LayerList::const_iterator l = mRedo.begin(); l != mRedo.end(); ++l)
		out_names.push_back((*l)->GetName());
}

void	WED_UndoMgr::Undo(void)
{
	++mEvents;
	DebugAssert(!mUndo.empty());
	WED_UndoLayer * undo = mUndo.back();
	WED_UndoLayer * redo = new WED_UndoLayer(mArchive, undo->GetName(), undo->GetFile(), undo->GetLine());
	mArchive->SetUndo(redo);
	int change_mask = undo->GetChangeMask();
	undo->Execute();
	mArchive->SetUndo(NULL);
	mRedo.push_front(redo);
	delete undo;
	mUndo.pop_back();
	if (!mUndo.empty()) mUndo.back()->SetWalk(false);		// a walk ends here
	mArchive->mOpCount--;
	mArchive->mCacheKey++;
	mArchive->BroadcastMessage(msg_ArchiveChanged,change_mask);
	if (mUndoSinceMark >= 0)  mUndoSinceMark--;
}

void	WED_UndoMgr::Redo(void)
{
	++mEvents;
	DebugAssert(!mRedo.empty());
	WED_UndoLayer * redo = mRedo.front();
	WED_UndoLayer * undo = new WED_UndoLayer(mArchive, redo->GetName(), redo->GetFile(), redo->GetLine());
	mArchive->SetUndo(undo);
	int change_mask = redo->GetChangeMask();
	redo->Execute();
	mArchive->SetUndo(NULL);
	mUndo.push_back(undo);
	delete redo;
	mRedo.pop_front();
	mArchive->mOpCount++;
	mArchive->mCacheKey++;
	mArchive->BroadcastMessage(msg_ArchiveChanged,change_mask);
	if (mUndoSinceMark >= 0)  mUndoSinceMark++;
}

void	WED_UndoMgr::PurgeUndo(void)
{
	++mEvents;
	for (LayerList::iterator l = mUndo.begin(); l != mUndo.end(); ++l)
		delete *l;
	mUndo.clear();
	mUndoSinceMark = -1;
}

void	WED_UndoMgr::PurgeRedo(void)
{
	for (LayerList::iterator l = mRedo.begin(); l != mRedo.end(); ++l)
		delete *l;
	mRedo.clear();
}

bool	WED_UndoMgr::ReleaseMemory(void)
{
	mUndoSinceMark = -1;
	if (mUndo.empty() && mRedo.empty()) return false;
	if (mUndo.size() > WARN_IF_LESS_LEVEL)
	{
		delete mUndo.front();
		mUndo.pop_front();
		return true;
	}

//	if(!ConfirmMessage("WED is low on memory.  May I purge the undo list to free up memory?", "Purge", "Cancel")) return false;

	if (!mRedo.empty())
	{
		PurgeRedo();
		return true;
	}

	delete mUndo.front();
	mUndo.pop_front();
	return true;

}
