/*
	Copyright 2017 TeamWin
	This file is part of TWRP/TeamWin Recovery Project.

	TWRP is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	TWRP is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with TWRP.  If not, see <http://www.gnu.org/licenses/>.
*/

// image.cpp - GUIImage object

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <stdlib.h>
#include <math.h>

#include <string>

extern "C" {
#include "../twcommon.h"
}
#include "minuitwrp/minui.h"

#include "rapidxml.hpp"
#include "objects.hpp"

GUIImage::GUIImage(xml_node<>* node) : GUIObject(node)
{
	mImage = NULL;
	mHighlightImage = NULL;
	isHighlighted = false;

	if (!node)
		return;

	mImage = LoadAttrImage(FindNode(node, "image"), "resource");
	mHighlightImage = LoadAttrImage(FindNode(node, "image"), "highlightresource");

	// Load the placement
	LoadPlacement(FindNode(node, "placement"), &mRenderX, &mRenderY, NULL, NULL, &mPlacement);

	if (mImage && mImage->GetResource())
	{
		mRenderW = mImage->GetWidth();
		mRenderH = mImage->GetHeight();

		// Adjust for placement
		if (mPlacement != TOP_LEFT && mPlacement != BOTTOM_LEFT)
		{
			if (mPlacement == CENTER)
				mRenderX -= (mRenderW / 2);
			else
				mRenderX -= mRenderW;
		}
		if (mPlacement != TOP_LEFT && mPlacement != TOP_RIGHT)
		{
			if (mPlacement == CENTER)
				mRenderY -= (mRenderH / 2);
			else
				mRenderY -= mRenderH;
		}
		SetPlacement(TOP_LEFT);
	}
}

int GUIImage::Render(void)
{
	if (!isConditionTrue())
		return 0;

	if (isHighlighted && mHighlightImage && mHighlightImage->GetResource()) {
		gr_blit(mHighlightImage->GetResource(), 0, 0, mRenderW, mRenderH, mRenderX, mRenderY);
		return 0;
	}
	else if (!mImage || !mImage->GetResource())
		return -1;

	gr_blit(mImage->GetResource(), 0, 0, mRenderW, mRenderH, mRenderX, mRenderY);
	return 0;
}

int GUIImage::SetRenderPos(int x, int y, int w, int h)
{
	if (w || h)
		return -1;

	mRenderX = x;
	mRenderY = y;
	return 0;
}

// Remember the tab the user came from so the capsule can glide across a page
// boundary instead of snapping to the new tab.
static int gLastNavPanelIndex = 0;

GUINavPill::GUINavPill(xml_node<>* node) : GUIImage(node)
{
	mTargetX = mRenderX;
	mCurX = (float)mRenderX;
	mStartX = mCurX;
	mAnimFrame = 0;
	mAnimating = false;
	mFollowVar = LoadAttrString(node, "var", "nav_panel_id");

	// Anchor the four targets to the placement X so display offsets and
	// theme scaling are preserved, then apply the relative tab spacing.
	int rawBase = LoadAttrIntScaleX(node, "x1", mRenderX);
	for (int i = 0; i < 4; i++) {
		char attr[8];
		snprintf(attr, sizeof(attr), "x%d", i + 1);
		int raw = LoadAttrIntScaleX(node, attr, rawBase);
		mPositions[i] = mRenderX + (raw - rawBase);
	}

	int index = DataManager::GetIntValue(mFollowVar);
	if (index < 0 || index > 3)
		index = 0;
	mIndex = index;
	mPrevIndex = index;
	mTargetX = mPositions[index];
	mCurX = (float)mTargetX;
	mStartX = mCurX;
	mRenderX = mTargetX;
}

void GUINavPill::SetTargetForIndex(int index, bool animate)
{
	if (index < 0 || index > 3)
		return;

	mTargetX = mPositions[index];
	if (!animate) {
		mCurX = (float)mTargetX;
		mRenderX = mTargetX;
		mAnimating = false;
	} else {
		// Restart the ease from wherever the capsule currently is.
		mStartX = mCurX;
		mAnimFrame = 0;
		mAnimating = (mRenderX != mTargetX);
	}
}

int GUINavPill::Update(void)
{
	if (!isConditionTrue() || !mAnimating)
		return 0;

	// Short fixed-length ease-out. The frame loop on this device is slow, so
	// 4 steps keeps the capsule snappy (well under half a second) instead of
	// visibly crawling between tabs.
	static const int NAV_ANIM_STEPS = 4;
	if (++mAnimFrame >= NAV_ANIM_STEPS) {
		mCurX = (float)mTargetX;
		mAnimating = false;
		mPrevIndex = mIndex;
	} else {
		float t = (float)mAnimFrame / (float)NAV_ANIM_STEPS;
		float inv = 1.0f - t;
		mCurX = mStartX + ((float)mTargetX - mStartX) * (1.0f - inv * inv * inv);
	}

	int x = (int)lroundf(mCurX);
	if (x != mRenderX) {
		mRenderX = x;
		return 2;
	}
	return mAnimating ? 2 : 0;
}

int GUINavPill::NotifyVarChange(const std::string& varName, const std::string& value)
{
	int ret = GUIImage::NotifyVarChange(varName, value);

	if (varName == mFollowVar) {
		int index = atoi(value.c_str());
		if (index >= 0 && index <= 3 && index != mIndex) {
			// Keep the tab we are leaving available for the next page.
			gLastNavPanelIndex = mIndex;
			mPrevIndex = mIndex;
			mIndex = index;
			SetTargetForIndex(index, true);
		}
	}
	return ret;
}

void GUINavPill::SetPageFocus(int inFocus)
{
	if (inFocus) {
		int index = DataManager::GetIntValue(mFollowVar);
		if (index < 0 || index > 3)
			index = 0;

		// Start where the previous tab left the capsule, then ease to the
		// tab that owns this page.
		mCurX = (float)mPositions[gLastNavPanelIndex];
		mRenderX = (int)lroundf(mCurX);
		mTargetX = mPositions[index];
		mStartX = mCurX;
		mAnimFrame = 0;
		mAnimating = (mRenderX != mTargetX);
		mPrevIndex = mIndex;
		mIndex = index;
	} else {
		// If a tab change arrived before the page lost focus, glide from the
		// tab we actually came from.
		gLastNavPanelIndex = (mIndex != mPrevIndex) ? mPrevIndex : mIndex;
		if (gLastNavPanelIndex < 0 || gLastNavPanelIndex > 3)
			gLastNavPanelIndex = 0;
	}
}

