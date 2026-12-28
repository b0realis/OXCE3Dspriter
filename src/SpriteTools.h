// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteEditing.h"
#include <cmath>

namespace OpenXcom::SpriteStudio
{
enum class Pick { Box, Colour, Area, Lasso };

// Selection coordinates are always in source pixels, independent of stage,
// zoom and panning. A connected area uses four neighbours, never diagonals.
struct Marquee
{
	Pixels mask;
	int x=0, y=0, w=0, h=0;
	int anchor=-1;
	Pick pick=Pick::Box;
	std::vector<int> polygon;
	explicit operator bool() const { return w>0 && h>0; }

	void rectangle(int width, int a, int b)
	{
		int u=a%width, v=a/width, s=b%width, t=b/width;
		x=std::min(u,s); y=std::min(v,t);
		w=std::abs(u-s)+1; h=std::abs(v-t)+1;
	}

	bool has(int index,int width) const
	{
		int u=index%width, v=index/width;
		return u>=x && u<x+w && v>=y && v<y+h && (mask.empty() || mask[index]);
	}

	void select(const Pixels &pixels, int width, int index, Pick mode)
	{
		*this = {};
		pick = mode;
		anchor = index;
		rectangle(width,index,index);
		if (mode==Pick::Box) return;
		if (mode==Pick::Lasso) { polygon.push_back(index); return; }
		mask.resize(pixels.size());
		auto include = [&](int i) {
			mask[i]=1;
			int a=std::min(x,i%width), b=std::min(y,i/width);
			w=std::max(x+w,i%width+1)-a; h=std::max(y+h,i/width+1)-b;
			x=a; y=b;
		};
		if (mode==Pick::Colour)
		{
			for (int i=0; i<int(pixels.size()); ++i) if (pixels[i]==pixels[index]) include(i);
			return;
		}
		std::vector<int> stack{index};
		include(index);
		while (!stack.empty())
		{
			int k=stack.back();
			stack.pop_back();
			for (int i : {k-width,k+width,k%width ? k-1 : k,(k+1)%width ? k+1 : k})
				if (i>=0 && i<int(pixels.size()) && !mask[i] && pixels[i]==pixels[index])
				{
					include(i);
					stack.push_back(i);
				}
		}
	}

	void drag(int width,int index)
	{
		if (pick==Pick::Box) rectangle(width,anchor,index);
		if (pick==Pick::Lasso && polygon.back()!=index)
		{
			polygon.push_back(index);
			int a=std::min(x,index%width), b=std::min(y,index/width);
			w=std::max(x+w,index%width+1)-a; h=std::max(y+h,index/width+1)-b;
			x=a; y=b;
		}
	}

	void finish(int width,int height)
	{
		if (polygon.size()<3) return;
		mask.resize(width*height);
		std::vector<int> intersections;
		for (int row=y; row<y+h; ++row)
		{
			intersections.clear();
			int a=polygon.back();
			for (int b : polygon)
			{
				int ay=a/width, by=b/width;
				if ((ay>row)!=(by>row))
					intersections.push_back(a%width + int(std::lround(double(row-ay)*(b%width-a%width)/(by-ay))));
				a=b;
			}
			std::sort(intersections.begin(),intersections.end());
			for (size_t j=1; j<intersections.size(); j+=2)
				for (int col=intersections[j-1]; col<=intersections[j]; ++col) mask[row*width+col]=1;
		}
		for (int p : polygon) mask[p]=1;
		polygon.clear();
	}

	Frame extract(const Frame &src,int width) const
	{
		Frame block{Pixels(w*h),{}};
		if (!src.effects.empty()) block.effects.resize(w*h);
		for (int j=0; j<h; ++j) for (int i=0; i<w; ++i)
		{
			int from=(y+j)*width+x+i;
			if (!has(from,width)) continue;
			block.pixels[j*w+i]=src.pixels[from];
			if (!block.effects.empty()) block.effects[j*w+i]=src.effects[from];
		}
		return block;
	}
};

inline void flip(Frame &src,int width,bool vertical)
{
	int height=int(src.pixels.size())/width;
	for (int j=0; j<height; ++j) for (int i=0; i<width; ++i)
	{
		int a=j*width+i, b=vertical ? (height-1-j)*width+i : j*width+width-1-i;
		if (a>=b) continue;
		std::swap(src.pixels[a],src.pixels[b]);
		if (!src.effects.empty()) std::swap(src.effects[a],src.effects[b]);
	}
}

// Keep zero transparent and keep brightness changes within their colour ramp.
inline unsigned char ramp(unsigned char index,int from,int to,int delta)
{
	if (!index || (from>=0 && index/16!=from)) return index;
	int group = to<0 ? index/16 : to;
	return static_cast<unsigned char>(16*group + std::clamp(index%16+delta,group==0 ? 1 : 0,15));
}
}
