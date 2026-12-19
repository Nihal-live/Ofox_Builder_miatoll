/*
	Copyright 2017 TeamWin
	This file is part of TWRP/TeamWin Recovery Project.

	Copyright (C) 2018-2025 OrangeFox Recovery Project
	This file is part of the OrangeFox Recovery Project.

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

// slider.cpp - GUISlider object
// Pulled & ported from https://raw.github.com/agrabren/RecoverWin/master/gui/slider.cpp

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
#include "../data.hpp"

#include <string>

extern "C" {
#include "../twcommon.h"
}
#include "minuitwrp/minui.h"

#include "rapidxml.hpp"
#include "objects.hpp"

GUISlider::GUISlider(xml_node<>* node) : GUIObject(node)
{
	xml_node<>* child;

	sAction = NULL;
	sSliderLabel = NULL;
	sSlider = NULL;
	sSliderUsed = NULL;
	sTouch = NULL;
	sTouchW = 20;

	if (!node)
	{
		LOGERR("GUISlider created without XML node\n");
		return;
	}

	// Load the resources
	child = FindNode(node, "resource");
	if (child)
	{
		sSlider = LoadAttrImage(child, "base");
		sSliderUsed = LoadAttrImage(child, "used");
		sTouch = LoadAttrImage(child, "touch");
	}

	// Load the text label
	sSliderLabel = new GUIText(node);
	if (sSliderLabel->Render() < 0)
	{
		delete sSliderLabel;
		sSliderLabel = NULL;
	}

	// Load the placement
	Placement TextPlacement = CENTER;
	LoadPlacement(FindNode(node, "placement"), &mRenderX, &mRenderY, &mRenderW, &mRenderH, &TextPlacement);

	if (sSlider && sSlider->GetResource()) {
		mRenderW = sSlider->GetWidth();
		mRenderH = sSlider->GetHeight();
	} else {
		mRenderW = mRenderH = 0;
	}
	if (TextPlacement == CENTER || TextPlacement == CENTER_X_ONLY) {
		mRenderX = mRenderX - (mRenderW / 2);
		if (TextPlacement == CENTER) {
			mRenderY = mRenderY - (mRenderH / 2);
		}
	}
	if (sSliderLabel) {
		int sTextX = mRenderX + (mRenderW / 2);
		int w, h;
		sSliderLabel->GetCurrentBounds(w, h);
		int sTextY = mRenderY + ((mRenderH - h) / 2);
		sSliderLabel->SetRenderPos(sTextX, sTextY);
		sSliderLabel->SetMaxWidth(mRenderW);
	}
	if (sTouch && sTouch->GetResource())
	{
		sTouchW = sTouch->GetWidth();  // Width of the "touch image" that follows the touch (arrow)
		sTouchH = sTouch->GetHeight(); // Height of the "touch image" that follows the touch (arrow)
	}

	//LOGINFO("mRenderW: %i mTouchW: %i\n", mRenderW, mTouchW);
	mActionX = mRenderX;
	mActionY = mRenderY;
	mActionW = mRenderW;
	mActionH = mRenderH;

	sAction = new GUIAction(node);

	sCurTouchX = mRenderX;
	sTargetTouchX = mRenderX;
	sAnimating = false;
	sDragging = false;
	sUpdate = 1;
}

GUISlider::~GUISlider()
{
	delete sAction;
	delete sSliderLabel;
}

int GUISlider::Render(void)
{
	if (!isConditionTrue())
		return 0;

	if (!sSlider || !sSlider->GetResource())
		return -1;

	// Draw the slider
	gr_blit(sSlider->GetResource(), 0, 0, mRenderW, mRenderH, mRenderX, mRenderY);

	// Draw the used. Never ask the texture for more pixels than it owns: a
	// smaller "used" image than the track used to make gr_blit read past the
	// end of the surface, which crashed recovery while dragging the slider.
	if (sSliderUsed && sSliderUsed->GetResource() && sCurTouchX > mRenderX)
	{
		// End the fill at the centre of the thumb: the whole rounded cap sits
		// under the knob, so the colour meets the knob edge with no gap and
		// never pokes out past its rounded corner.
		int usedW = (sCurTouchX - mRenderX) + (sTouchW / 2);
		int usedH = mRenderH;
		int imgW = (int)sSliderUsed->GetWidth();
		int imgH = (int)sSliderUsed->GetHeight();
		if (usedW > mRenderW)
			usedW = mRenderW;
		if (usedW > imgW)
			usedW = imgW;
		if (usedH > imgH)
			usedH = imgH;
		gr_blit(sSliderUsed->GetResource(), 0, 0, usedW, usedH, mRenderX, mRenderY);
	}

	// Draw the touch icon
	if (sTouch && sTouch->GetResource())
		gr_blit(sTouch->GetResource(), 0, 0, sTouchW, sTouchH, sCurTouchX, (mRenderY + ((mRenderH - sTouchH) / 2)));

	if (sSliderLabel) {
		int ret = sSliderLabel->Render();
		if (ret < 0)		return ret;
	}

	if (HasFocus()) {
		gr_color(mFocusColor.red, mFocusColor.green, mFocusColor.blue, mFocusColor.alpha);
		gr_draw_rect(mRenderX + 2, mRenderY + 2, mRenderW - 4, mRenderH - 4, 3);
	}

	sUpdate = 0;
	return 0;
}

int GUISlider::Update(void)
{
	if (!isConditionTrue())
		return 0;

	if (sAnimating)
	{
		// Drag is tracked 1:1 in NotifyTouch; only the release/cancel return
		// is animated, and it settles in a few frames so it never feels slow.
		int delta = sTargetTouchX - sCurTouchX;
		if (delta == 0 || abs(delta) < 4) {
			sCurTouchX = sTargetTouchX;
			sAnimating = false;
		} else {
			int step = delta / 2;
			if (step == 0)
				step = (delta > 0) ? 1 : -1;
			sCurTouchX += step;
		}
		return 2;
	}

	if (sUpdate)
		return 2;
	return 0;
}

int GUISlider::NotifyTouch(TOUCH_STATE state, int x, int y)
{
	if (!isConditionTrue())
		return -1;

	switch (state)
	{
	case TOUCH_START:
		if (x >= mRenderX && x <= mRenderX + sTouchW &&
			y >= mRenderY && y <= mRenderY + mRenderH)
		{
			sCurTouchX = x - (sTouchW / 2);
			if (sCurTouchX < mRenderX)
				sCurTouchX = mRenderX;
			sTargetTouchX = sCurTouchX;
			sAnimating = false;
			sDragging = true;
		}
		break;

	case TOUCH_DRAG:
		if (!sDragging)
			return 0;
		if (y < mRenderY - sTouchH || y > mRenderY + (sTouchH * 2))
		{
			sTargetTouchX = mRenderX;
			sAnimating = true;
			sDragging = false;
			sUpdate = 1;
			break;
		}
		sTargetTouchX = x - (sTouchW / 2);
		if (sTargetTouchX < mRenderX)
			sTargetTouchX = mRenderX;
		if (sTargetTouchX > mRenderX + mRenderW - sTouchW)
			sTargetTouchX = mRenderX + mRenderW - sTouchW;
		// Follow the finger immediately instead of easing behind it.
		if (sCurTouchX != sTargetTouchX) {
			sCurTouchX = sTargetTouchX;
			sUpdate = 1;
		}
		sAnimating = false;
		break;

	case TOUCH_RELEASE:
		if (!sDragging)
			return 0;

		// Compare the target (not the eased visual position) so a fast swipe
		// still confirms even while the thumb is catching up.
		if (sTargetTouchX >= mRenderX + mRenderW - sTouchW) {

#ifndef TW_NO_HAPTICS
			DataManager::Vibrate("tw_button_vibrate");
#endif

			sAction->doActions();
		}

		sTargetTouchX = mRenderX;
		sAnimating = true;
		sDragging = false;
		sUpdate = 1;
	case TOUCH_REPEAT:
	case TOUCH_HOLD:
		break;
	}
	return 0;
}
