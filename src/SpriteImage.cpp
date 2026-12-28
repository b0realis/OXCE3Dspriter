// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteImage.h"
#include "../lodepng.h"
#include <SDL_image.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <unordered_map>

namespace OpenXcom::SpriteStudio
{
namespace
{
using Error = std::runtime_error;
constexpr size_t MaxFile = 64 * 1024 * 1024;

bool valid(unsigned w, unsigned h)
{
	return w && h && w <= 65535 && h <= 65535 && w <= 32000000 / h;
}

int nearest(const Colors &palette, int r, int g, int b, int preferred = 1)
{
	int best = 1000000, index = preferred;
	// Never turn an opaque pixel into a hole. Prefer its own index on ties.
	for (int i = 1; i < 256; ++i)
	{
		auto c = palette[i];
		int distance = (r-c.r)*(r-c.r) + (g-c.g)*(g-c.g) + (b-c.b)*(b-c.b);
		if (distance < best || (distance == best && i == preferred))
		{
			best = distance;
			index = i;
		}
	}
	return index;
}

// Walk length-prefixed GIF blocks before SDL_image decodes the first image.
// A second image would silently lose animation on a sheet round trip.
Image readGif(const Pixels &bytes)
{
	auto word = [&](size_t p) { return bytes.at(p) + 256 * bytes.at(p+1); };
	int w = word(6), h = word(8);
	if (!valid(w,h)) throw Error("Invalid GIF dimensions");
	auto table = [](int flag) { return flag & 128 ? 6 << (flag & 7) : 0; };
	size_t pos = 13 + table(bytes.at(10));
	bool found = false;
	while (pos < bytes.size())
	{
		int tag = bytes[pos++];
		if (tag == 0x3b) break;
		if (tag == 0x21) ++pos;
		else if (tag == 0x2c)
		{
			if (found) throw Error("Animated GIF. Open a single sheet instead.");
			if (word(pos) || word(pos+2) || word(pos+4) != w || word(pos+6) != h)
				throw Error("GIF must be a full-size sheet");
			pos += 10 + table(bytes.at(pos+8));
			found = true;
		}
		else throw Error("Invalid GIF block");
		while (auto size = bytes.at(pos++)) pos += size;
	}
	if (!found) throw Error("Empty GIF");
	auto *rw = SDL_RWFromConstMem(bytes.data(), int(bytes.size()));
	if (!rw) throw Error("Cannot read GIF");
	std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> s(IMG_Load_RW(rw,1), SDL_FreeSurface);
	if (!s || s->w != w || s->h != h || !s->format->palette || s->format->BitsPerPixel != 8)
		throw Error("An indexed GIF is required");
	Image img;
	img.w = w;
	img.h = h;
	img.transparent = s->flags & SDL_SRCCOLORKEY ? int(s->format->colorkey) : -1;
	auto *p = s->format->palette;
	std::copy_n(p->colors, std::min(p->ncolors,256), img.colors.begin());
	img.pixels.resize(w*h);
	for (int y=0; y<h; ++y)
		std::copy_n(static_cast<Uint8 *>(s->pixels)+y*s->pitch, w, img.pixels.data()+y*w);
	return img;
}

// A static GIF with a global colour table. Reset the LZW dictionary just
// before the 9-bit code width would grow. This bounds scratch space and
// keeps runs of identical sprite pixels compact.
Pixels writeGif(const Image &img)
{
	Pixels out{'G','I','F','8','9','a'};
	auto size = [&] {
		for (int n : {img.w,img.h}) { out.push_back(Uint8(n)); out.push_back(Uint8(n >> 8)); }
	};
	size();
	out.insert(out.end(), {247,0,0});
	for (auto c : img.colors) out.insert(out.end(), {c.r,c.g,c.b});
	if (img.transparent >= 0)
		out.insert(out.end(), {0x21,0xf9,4,1,0,0,Uint8(img.transparent),0});
	out.insert(out.end(), {0x2c,0,0,0,0});
	size();
	out.insert(out.end(), {0,8});
	size_t block = 0;
	auto byte = [&](Uint8 b) {
		if (!block || out[block] == 255) { block = out.size(); out.push_back(0); }
		++out[block];
		out.push_back(b);
	};
	unsigned bits = 0, count = 0;
	auto code = [&](unsigned value) {
		bits |= value << count;
		count += 9;
		while (count >= 8) { byte(Uint8(bits)); bits >>= 8; count -= 8; }
	};
	std::unordered_map<int,int> dict;
	int prefix = img.pixels.front();
	code(256);
	for (size_t i=1; i<img.pixels.size(); ++i)
	{
		int next = img.pixels[i];
		auto entry = dict.emplace(prefix*256+next, 258+int(dict.size()));
		if (!entry.second) { prefix = entry.first->second; continue; }
		code(prefix);
		prefix = next;
		if (dict.size() == 250) { code(256); dict.clear(); }
	}
	code(prefix);
	code(257);
	if (count) byte(Uint8(bits));
	out.insert(out.end(), {0,0x3b});
	return out;
}
}

void Image::useZero()
{
	if (transparent > 0)
	{
		std::swap(colors[0],colors[transparent]);
		if (!alpha.empty()) std::swap(alpha[0],alpha[transparent]);
		for (auto &v : pixels) v = !v ? Uint8(transparent) : v == transparent ? 0 : v;
	}
	transparent = 0;
}

Uint8 nearestColour(const Colors &palette, SDL_Color color)
{
	return Uint8(nearest(palette, color.r, color.g, color.b));
}

Mapping PixelGrid::blend(const Colors &palette) const
{
	Mapping map{};
	auto mix=[&](int a,int b){return (a*(100-opacity)+b*opacity+50)/100;};
	for (int i=0;i<256;++i)
	{
		auto c=palette[i];
		map[i]=opacity==0 ? Uint8(i) : Uint8(nearest(palette,
			mix(c.r,color.r),mix(c.g,color.g),mix(c.b,color.b),i));
	}
	return map;
}

Mapping matchPalette(const Colors &from, const Colors &to)
{
	Mapping map{};
	for (int i=1; i<256; ++i) map[i] = Uint8(nearest(to,from[i].r,from[i].g,from[i].b,i));
	return map;
}

Image decodeImage(const Pixels &bytes, const Colors *convert)
{
	if (bytes.size() < 13 || bytes.size() > MaxFile) throw Error("Empty or oversized image");
	if (bytes[0]=='G' && bytes[1]=='I' && bytes[2]=='F') return readGif(bytes);
	lodepng::State state;
	unsigned w=0, h=0;
	if (lodepng_inspect(&w,&h,&state,bytes.data(),bytes.size()) || !valid(w,h))
		throw Error("Expected a PNG or GIF up to 32 million pixels");
	// The static PNG decoder would silently drop all later APNG frames.
	for (size_t pos=8;pos+12<=bytes.size();)
	{
		auto *chunk=bytes.data()+pos;
		if (lodepng_chunk_type_equals(chunk,"acTL")) throw Error("Animated PNG. Open a single sheet instead.");
		if (lodepng_chunk_type_equals(chunk,"IDAT")) break;
		pos+=12u+size_t(lodepng_chunk_length(chunk));
	}
	bool indexed = state.info_png.color.colortype == LCT_PALETTE;
	if (!indexed && !convert) throw Error("RGB image. Choose Convert to map it to the active palette.");
	Image img;
	img.w = int(w);
	img.h = int(h);
	Pixels data;
	state.decoder.color_convert = !indexed;
	if (lodepng::decode(data,w,h,state,bytes)) throw Error("Cannot decode PNG");
	img.pixels.resize(w*h);
	if (!indexed)
	{
		img.colors = *convert;
		for (size_t i=0; i<img.pixels.size(); ++i)
		{
			auto *p = &data[4*i];
			if (p[3] && p[3]!=255) throw Error("Partial alpha. Use hard transparency first.");
			if (p[3]) img.pixels[i] = Uint8(nearest(*convert,p[0],p[1],p[2]));
		}
		return img;
	}
	auto &color = state.info_png.color;
	img.transparent = -1;
	for (unsigned i=0; i<color.palettesize; ++i)
	{
		auto *p = color.palette + i*4;
		img.colors[i] = {p[0],p[1],p[2],0};
		if (p[3] == 255) continue;
		if (!p[3] && img.transparent<0) img.transparent=int(i);
		else if (img.alpha.empty())
		{
			img.alpha.assign(256,255);
			for (unsigned j=0; j<color.palettesize; ++j) img.alpha[j]=color.palette[4*j+3];
		}
	}
	const unsigned depth = color.bitdepth;
	if (depth == 8) img.pixels.swap(data);
	else for (size_t i=0; i<img.pixels.size(); ++i)
		img.pixels[i] = Uint8((data[i*depth/8] >> (8-depth-i*depth%8)) & ((1u<<depth)-1));
	if (*std::max_element(img.pixels.begin(),img.pixels.end()) >= color.palettesize)
		throw Error("Missing palette entry");
	return img;
}

Image readImage(const std::string &filename, const Colors *convert)
{
	std::ifstream stream(std::filesystem::u8path(filename), std::ios::binary | std::ios::ate);
	auto length = stream.tellg();
	if (length <= 0 || length > std::streamoff(MaxFile)) throw Error("Cannot open file or file too large");
	Pixels bytes(static_cast<size_t>(length));
	stream.seekg(0);
	if (!stream.read(reinterpret_cast<char *>(bytes.data()),length)) throw Error("Cannot read image");
	return decodeImage(bytes,convert);
}

Pixels encodeImage(const Image &img, bool gif)
{
	if (!valid(img.w,img.h) || size_t(img.w)*img.h != img.pixels.size())
		throw Error("Invalid image dimensions");
	if (gif && !img.alpha.empty()) throw Error("GIF cannot preserve multiple or partial alpha entries. Choose PNG.");
	if (gif) return writeGif(img);
	lodepng::State state;
	state.encoder.auto_convert = 0;
	for (auto *format : {&state.info_png.color, &state.info_raw})
	{
		format->colortype = LCT_PALETTE;
		format->bitdepth = 8;
		for (int i=0; i<256; ++i)
		{
			auto c = img.colors[i];
			if (lodepng_palette_add(format, c.r,c.g,c.b, img.alpha.empty() ? (i==img.transparent ? 0 : 255) : img.alpha.at(i)))
				throw Error("Palette error");
		}
	}
	Pixels png;
	if (lodepng::encode(png,img.pixels.data(),img.w,img.h,state)) throw Error("PNG error");
	return png;
}

bool Document::fits() const
{
	return valid(w,h) && cellW>0 && cellH>0 && !(w%cellW) && !(h%cellH) && count()<=32768;
}

Pixels Document::cell(int index) const
{
	if (!fits() || index < 0 || index >= count()) throw Error("Invalid cell");
	Pixels result(cellW*cellH);
	int offset = index%columns()*cellW + index/columns()*cellH*w;
	for (int y=0; y<cellH; ++y) std::copy_n(&pixels.at(offset+y*w),cellW,result.data()+y*cellW);
	return result;
}

void Document::put(int index, const Pixels &data)
{
	if (!fits() || index < 0 || index >= count() || data.size()!=size_t(cellW)*cellH)
		throw Error("Invalid replacement cell");
	int offset = index%columns()*cellW + index/columns()*cellH*w;
	for (int y=0; y<cellH; ++y) std::copy_n(data.data()+y*cellW,cellW,&pixels.at(offset+y*w));
}
}
