#include "LR2_skindraw.h"
#include "Engine.h"
#include "LR2_skinobject.h"
#include "LR2_skinload.h"
#include "arena_graph_atlas.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef _WIN32
#include "En_dxlibstub.h"
#endif // _WIN32

int InitDrawingBuffer(DrawingBuf *drb){
	for (int i = 0; i < drb->count; i++) {
		drb->dstd[i] = {};
	}
	drb->count = 0;
	for (int i = 0; i < 20; i++) {
		drb->top[i] = -1;
		drb->bottom[i] = -1;
		drb->isHidSud[i] = -1;
	}
	return 1;
}

int AllocDrawingBuffer(DrawingBuf *drb){
	drb->max = 2000;
	drb->count = 0;
	for (int i = 0; i < 20; i++) {
		drb->isHidSud[i] = -1;
		drb->top[i] = -1;
		drb->bottom[i] = -1;
	}
	drb->dstd = (DSTdraw *)malloc(drb->max * sizeof(DSTdraw));
	if (drb->dstd == (DSTdraw *)0x0) {
		ErrorLogAdd("描画用バッファのメモリ取得に失敗しました。\n");
		return -1;
	}
	return 1;
}

int ReallocDrawingBuffer(DrawingBuf *drb){
	drb->max = drb->max + 1000;
	drb->dstd = (DSTdraw *)realloc(drb->dstd, drb->max * sizeof(DSTdraw));
	assert(drb->dstd != nullptr);
	if (drb->dstd == (DSTdraw *)0x0) {
		ErrorLogAdd("描画用バッファのメモリ再取得に失敗しました。\n");
		return -1;
	}
	return 1;
}

DSTdraw DSTDbyTime(DSTdraw *dstd1, DSTdraw *dstd2, double t1, double t2, double tO) {
	DSTdraw ret{};
	
	ret.x = ByTime(dstd1->x, dstd2->x, t1, t2, tO);
	ret.y = ByTime(dstd1->y, dstd2->y, t1, t2, tO);
	ret.w = ByTime(dstd1->w, dstd2->w, t1, t2, tO);
	ret.h = ByTime(dstd1->h, dstd2->h, t1, t2, tO);
	ret.sortID = ByTime(dstd1->sortID, dstd2->sortID, t1, t2, tO);
	ret.a = ByTime(dstd1->a, dstd2->a, t1, t2, tO);
	ret.r = ByTime(dstd1->r, dstd2->r, t1, t2, tO);
	ret.g = ByTime(dstd1->g, dstd2->g, t1, t2, tO);
	ret.b = ByTime(dstd1->b, dstd2->b, t1, t2, tO);
	ret.angle = ByTime(dstd1->angle, dstd2->angle, t1, t2, tO);

	ret.blend = dstd1->blend;
	ret.filter = dstd1->filter;
	ret.time = 0;
	ret.center = dstd1->center;
	ret.isDrawBackbox = dstd1->isDrawBackbox; //DEBUG: not in original code
	return ret;
}

DSTdraw SetDSTdrawByTime(DSTstruct dst, double time) {
	int tStart, tEnd;
	int t = time, t2;
	DSTdraw oBuf{};

	DSTdraw *rDstd;
	int select;

	if (dst.dstCount > 0 && dst.dataSize > 0) {
		tStart = dst.draw[0].time;
		tEnd = dst.draw[dst.dstCount -1].time;

		t2 = tEnd;
		if (tStart <= tEnd && tStart <= t && (0 <= dst.loop || t <= tEnd)) {
			if (tStart == tEnd || dst.loop == tEnd) {
				if (t < t2) {
					t2 = t;
				}
			}
			else if (dst.loop < tEnd) {
				t2 = t;
				if (tEnd < t) {
					t2 = (t - dst.loop) % (tEnd - dst.loop) + dst.loop;
				}
			}
			else {
				t2 = 0;
			}

			select = 0;
			for (int i = 0; i < dst.dstCount; i++) {
				if (dst.draw[i].time <= t2) {
					select = i;
				}
			}
			rDstd = &dst.draw[select];

			if (t2 != rDstd->time && select != dst.dstCount - 1 ) {
				oBuf.x = ChangeValueByTime((double)rDstd->x, (double)rDstd[1].x, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.y = ChangeValueByTime((double)rDstd->y, (double)rDstd[1].y, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.w = ChangeValueByTime((double)rDstd->w, (double)rDstd[1].w, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.h = ChangeValueByTime((double)rDstd->h, (double)rDstd[1].h, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.sortID = ChangeValueByTime((double)rDstd->sortID, (double)rDstd[1].sortID, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.a = ChangeValueByTime((double)rDstd->a, (double)rDstd[1].a, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.r = ChangeValueByTime((double)rDstd->r, (double)rDstd[1].r, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.g = ChangeValueByTime((double)rDstd->g, (double)rDstd[1].g, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.b = ChangeValueByTime((double)rDstd->b, (double)rDstd[1].b, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.angle = ChangeValueByTime((double)rDstd->angle, (double)rDstd[1].angle, (double)rDstd->time, (double)rDstd[1].time, (double)t2, rDstd->acc);
				oBuf.blend = rDstd->blend;
				oBuf.center = rDstd->center;
				oBuf.filter = rDstd->filter;
				oBuf.time = 0;
				return oBuf;
			}
			oBuf.x = rDstd->x;
			oBuf.y = rDstd->y;
			oBuf.w = rDstd->w;
			oBuf.h = rDstd->h;
			oBuf.a = rDstd->a;
			oBuf.r = rDstd->r;
			oBuf.g = rDstd->g;
			oBuf.b = rDstd->b;
			oBuf.sortID = rDstd->sortID;
			oBuf.angle = rDstd->angle;
			oBuf.blend = rDstd->blend;
			oBuf.filter = rDstd->filter;
			oBuf.center = rDstd->center;
			oBuf.time = 0;
			return oBuf;
		}
	}
	oBuf.time = -1;
	return oBuf;
}


int GetSRCcycleNow(SRCstruct src, double time){
	int ret;

	if (time < 0.0) return 0;
	if (src.graphcount <= 0) return 0;
	
	if (src.cycle < 0) ret = 0;
	else if (src.cycle == 0) ret = 0;
	else ret = ((int)time % src.cycle) * src.graphcount / src.cycle;

	if (src.graphcount <= ret || ret < 0) ret = 0;

	return ret;
}

int AddDrawingBufferT(DrawingBuf *drb, int grHandle, DSTdraw *dstd){
	if ((drb->isDisabled == 0) && (grHandle != -1)) {
		dstd->fontHandle = grHandle;
		dstd->grHandle = -1;
		if (drb->count == drb->max) {
			ReallocDrawingBuffer(drb);
		}
		if (drb->count < drb->max) {
			memcpy(&drb->dstd[drb->count], dstd, sizeof(DSTdraw));
			drb->count = drb->count + 1;
			return 1;
		}
		return 0;
	}
	return 0;
}

int AddDrawingBuffer_Text(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T) {
	DSTdraw tDstd;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	tDstd.fontHandle = src->fontHandle;
	if (tDstd.fontHandle == -1) return 0;
	tDstd.angle = src->cycle;
	tDstd.subHandle = src->st;
	tDstd.align = src->align;
	if (tDstd.time != -1) AddDrawingBufferT(drb, tDstd.fontHandle, &tDstd);
	return 1;
}

int AddDrawingBuffer_TextXY(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, int handle, int x, int y) {
	DSTdraw tDstd;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	tDstd.fontHandle = src->fontHandle;
	if (tDstd.fontHandle == -1) return 0;
	tDstd.angle = src->cycle;
	tDstd.subHandle = handle;
	tDstd.align = src->align;
	tDstd.x += x;
	tDstd.y += y;
	if (tDstd.time != -1) AddDrawingBufferT(drb, tDstd.fontHandle, &tDstd);
	return 1;
}


int AddDrawingBuffer(DrawingBuf *drb, int grHandle, DSTdraw *dstd){
	if ((drb->isDisabled == 0) && (grHandle != -1)) {
		dstd->grHandle = grHandle;
		dstd->fontHandle = -1;
		if (drb->count == drb->max) {
			ReallocDrawingBuffer(drb);
		}
		memcpy(&drb->dstd[drb->count], dstd, sizeof(DSTdraw));
		drb->count = drb->count + 1;
		return 1;
	}
	return 0;
}

int AddDrawingBuffer_BarGraph(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, double min, double max, double val) {
	DSTdraw tDstd;
	int grh;

	if (dst->dstCount <= 0 || dst->dataSize <= 0 || src->graphcount <= 0) return 0;

	grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T))];

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));

	if (min == max || val <= min) return -1;
	if (val >= max) val = max;
	val = val / (max - min);
	if (src->op2 == 0) tDstd.w *= val;
	else if (src->op2 == 1) tDstd.h *= val;
	if (tDstd.time != -1 && grh != -1) {
		AddDrawingBuffer(drb, grh, &tDstd);
	}
	return 0;
}

int AddDrawingBuffer_Image(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T) {
	DSTdraw tDstd;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));

	if (tDstd.time != -1 && src->inArray < src->graphcount && src->inArray > -1) {
		AddDrawingBuffer(drb, src->grHandles[src->inArray], &tDstd);
	}

	return 1;
}

int AddDrawingBuffer_OnMouse(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, inputStructure *input, int panel) {
	DSTdraw tDstd;
	int grh;
	
	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	grh = GetSRCcycleNow(*src, GetTimeLapse(src->timer, T));
	tDstd.x += src->op2;
	tDstd.y += src->op3;
	tDstd.w = src->op4;
	tDstd.h = src->op5;

	if (MouseOnDSTD(&tDstd, &input->mouse_oldX, &input->mouse_oldY) && (src->op1 == 0 || src->op1 == panel)) {
		tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
		if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, src->grHandles[grh], &tDstd);
	}
	return 0;
}

int AddDrawingBuffer_LN(DrawingBuf *drb, SRCstruct *srcLs, SRCstruct *srcLe, SRCstruct *srcLb, DSTstruct *dst, Timer *T, float shiftX, float shiftY, float longY, float sizeX, float sizeY, int active) {
	DSTdraw tDstd;
	int grh;

	if (dst->dstCount <= 0 || dst->dataSize <= 0 || srcLs->graphcount <= 0 || srcLe->graphcount <= 0 || srcLb->graphcount <= 0) return 0;

	int alpha = active != -1 ? 255 : 128;

	//body
	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	tDstd.w += sizeX;
	tDstd.h += sizeY;
	tDstd.x -= sizeX * 0.5;
	tDstd.y -= sizeY * 0.5;
	if (active == 0) {
		grh = srcLb->grHandles[0];
	}
	else if (srcLb->timer == dst->timer) {
		grh = srcLb->grHandles[GetSRCcycleNow(*srcLb, GetTimeLapse(srcLb->timer, T) - dst->draw->time)];
	}
	else {
		grh = srcLb->grHandles[GetSRCcycleNow(*srcLb, GetTimeLapse(srcLb->timer, T))];
	}
	tDstd.x += shiftX;
	tDstd.subHandle = dst->n;
	tDstd.blend = 1;
	tDstd.a = alpha;
	tDstd.y += longY + tDstd.h;
	tDstd.h = shiftY - longY - tDstd.h;
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	//start
	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	tDstd.w += sizeX;
	tDstd.h += sizeY;
	tDstd.x -= sizeX * 0.5;
	tDstd.y -= sizeY * 0.5;
	tDstd.sortID += 2;
	if (active == 0) {
		grh = srcLs->grHandles[0];
	}
	else if (srcLs->timer == dst->timer) {
		grh = srcLs->grHandles[GetSRCcycleNow(*srcLs, GetTimeLapse(srcLs->timer, T) - dst->draw->time)];
	}
	else {
		grh = srcLs->grHandles[GetSRCcycleNow(*srcLs, GetTimeLapse(srcLs->timer, T))];
	}
	tDstd.x += shiftX;
	tDstd.subHandle = dst->n;
	tDstd.blend = 1;
	tDstd.a = alpha;
	tDstd.y += shiftY;
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	//end
	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	tDstd.w += sizeX;
	tDstd.h += sizeY;
	tDstd.x -= sizeX * 0.5;
	tDstd.y -= sizeY * 0.5;
	tDstd.sortID += 1;
	if (active == 0) {
		grh = srcLe->grHandles[0];
	}
	else if (srcLe->timer == dst->timer) {
		grh = srcLe->grHandles[GetSRCcycleNow(*srcLe, GetTimeLapse(srcLe->timer, T) - dst->draw->time)];
	}
	else {
		grh = srcLe->grHandles[GetSRCcycleNow(*srcLe, GetTimeLapse(srcLe->timer, T))];
	}
	tDstd.x += shiftX;
	tDstd.subHandle = dst->n;
	tDstd.blend = 1;
	tDstd.a = alpha;
	tDstd.y += longY;
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	return 1;
}

int AddDrawingBuffer_PlayArea(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, float shiftX, float shiftY, int alpha, float sizeX, float sizeY, char flag) {
	DSTdraw tDstd;
	int grh;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	tDstd.w += sizeX;
	tDstd.h += sizeY;
	tDstd.x -= sizeX * 0.5;
	tDstd.y -= sizeY * 0.5;
	if (src->graphcount <= 0) return 0;
	
	if (src->timer == dst->timer) {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T) - dst->draw->time)];
	}
	else {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T))];
	}
	tDstd.x += shiftX;
	tDstd.y += shiftY;
	tDstd.filter = 0;
	tDstd.blend = 1;
	if (alpha >= 0) tDstd.a = alpha;
	tDstd.subHandle = (flag == 0) ? -1 : dst->n;
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	return 1;
}

int AddDrawingBuffer_Gauge(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, int hp, char isSurvival) {
	DSTdraw tDstd;
	int grh,tremble,cyc=0;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;
	
	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));

	if (src->graphcount > 4 && src->cycle > 0) {
		cyc = (src->graphcount/4) * ((int)GetTimeLapse(src->timer, T) % src->cycle) / src->cycle * 4;
	}

	tremble = hp - GetRand(2);
	for (int i = 1; i <= 50; i++) {
		if (isSurvival == 0) {
			if (1 <= i && i < 40) {
				if ((i < tremble || hp <= i || i == 1) && i <= hp)
					grh = src->grHandles[cyc + 1];
				else
					grh = src->grHandles[cyc + 3];
			}
			else {
				if (tremble <= i && i < hp && i != 1)
					grh = src->grHandles[cyc + 2];
				else if(hp < i)
					grh = src->grHandles[cyc + 2];
				else
					grh = src->grHandles[cyc];
			}
		}
		else if (i < tremble || hp <= i || i == 1) {
			if(hp < i)
				grh = src->grHandles[cyc + 2];
			else
				grh = src->grHandles[cyc];
		}
		else grh = src->grHandles[cyc + 2];

		if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);
		tDstd.x += src->op1;
		tDstd.y += src->op2;
	}
	return 1;
}

int AddDrawingBuffer_BGA(DrawingBuf *drb, SRCstruct */*src*/, DSTstruct *dst, Timer *T, int grHandle, char flag) {
	DSTdraw tDstd;
	int x, y;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	
	GetGraphSize(grHandle, &x, &y);
	if (x < 256){
		tDstd.x += tDstd.w / 256.0 * (256.0 - x) * 0.5; // *0.00390625 /256
		tDstd.w *= x / 256.0;
	}
	if (y < 256) {
		tDstd.h *= y / 256.0;
	}
	if (flag == 0) tDstd.sortID++;
	
	tDstd.isDrawBackbox = flag;

	if (tDstd.time != -1 && grHandle != -1) AddDrawingBuffer(drb, grHandle, &tDstd);

	return 1;
}

int AddDrawingBuffer_Scratch(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, int angle) {
	DSTdraw tDstd;
	int grh;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));

	if (src->graphcount <= 0) return 0;

	if (src->timer == dst->timer) {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T) - dst->draw->time)];
	}
	else {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T))];
	}
	tDstd.angle = angle;
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	return 1;
}

int AddDrawingBuffer_Image2(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T) {
	DSTdraw tDstd;
	int grh;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));

	if (src->graphcount <= 0) return 0;

	if (src->timer == dst->timer) {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T) - dst->draw->time)];
	}
	else {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T))];
	}
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	return 1;
}

int AddDrawingBuffer_Object(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, int x, int y) {
	DSTdraw tDstd;
	int grh;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	tDstd.x += x;
	tDstd.y += y;

	if (src->graphcount <= 0) return 0;

	if (src->timer == dst->timer) {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T) - dst->draw->time)];
	}
	else {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T))];
	}
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	return 1;
}

int AddDrawingBuffer_ObjectAlpha(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, int x, int y, int a) {
	DSTdraw tDstd;
	int grh;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));

	if (src->graphcount <= 0) return 0;

	if (src->timer == dst->timer) {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T) - dst->draw->time)];
	}
	else {
		grh = src->grHandles[GetSRCcycleNow(*src, GetTimeLapse(src->timer, T))];
	}
	tDstd.x += x;
	tDstd.y += y;
	tDstd.blend = 1;
	tDstd.a = a;
	if (tDstd.time != -1 && grh != -1) AddDrawingBuffer(drb, grh, &tDstd);

	return 1;
}

int AddDrawingBuffer_EventLoading(DrawingBuf *drb, int grHandle, DSTstruct *dst, Timer *T, int x, int y) {
	DSTdraw tDstd;

	if (dst->dstCount <= 0 || dst->dataSize <= 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));

	tDstd.x += x;
	tDstd.y += y;
	if (tDstd.time != -1 && grHandle != -1) AddDrawingBuffer(drb, grHandle, &tDstd);

	return 1;
}

int AddDrawingBuffer_Lunaris(DrawingBuf *drb, SRCstruct *src, DSTdraw *dstd, Timer *T) {
	int grh;

	if (src->graphcount <= 0) return 0;

	grh = GetSRCcycleNow(*src, GetTimeLapse(src->timer, T));
	if (dstd->time != -1 && src->grHandles[grh] != -1) AddDrawingBuffer(drb, src->grHandles[grh], dstd);

	return 1;
}

int AddDrawingBuffer_Numbers(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T, int number, int x, int y) {
	DSTdraw tDstd;
	int grh,cyc,grct;
	CSTR str;

	if (dst->dstCount <= 0 || dst->dataSize <= 0 || src->op3 <= 0 || src->op2 <= -1 || src->op2 >= 3) return 0;

	cyc = 0;
	grct = 0;
	if (src->graphcount % 10 == 0){
		grct = 1;
		if(src->cycle > 0) cyc = (src->graphcount / 10) * ((int)GetTimeLapse(src->timer, T) % src->cycle) / src->cycle * 10;
	}
	if (src->graphcount % 11 == 0) {
		grct = 2;
		if (src->cycle > 0) cyc = (src->graphcount / 11) * ((int)GetTimeLapse(src->timer, T) % src->cycle) / src->cycle * 11;
	}
	if (src->graphcount % 24 == 0) {
		grct = 3;
		if (src->cycle > 0) cyc = (src->graphcount / 24) * ((int)GetTimeLapse(src->timer, T) % src->cycle) / src->cycle * 24;
	}
	if (grct == 0) return 0;
	if (grct != 3 && number < 0) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	if (tDstd.time == -1) return 0;

	tDstd.x += x;
	tDstd.y += y;
	//op2 : align
	if (src->op2 == 0) {
		cstrSprintf(&str, "%10d", abs(number));
		str.lastCut(src->op3);
	}
	else if (src->op2 == 1) {
		cstrSprintf(&str, "%d          ", abs(number));
		str.nullAtPos(src->op3);
	}
	else if (src->op2 == 2) {
		int blanks = src->op3 - CountDigit(number);
		if (blanks < 0)	blanks = 0;
		tDstd.x += blanks * tDstd.w * 0.5;

		cstrSprintf(&str, "%d          ", abs(number));
		str.nullAtPos(src->op3);
	}

	if (grct == 3) {
		if (number < 0) grh = src->grHandles[cyc + 23];
		else grh = src->grHandles[cyc + 11];
		AddDrawingBuffer(drb, grh, &tDstd);
		tDstd.x += tDstd.w;
	}
	if (number < 0 && src->graphcount == 24) cyc += 12;

	for (int i = 0; i < str.length(); i++) {
		switch (*str.atPos(i)) {
			case ' ':
				if (grct != 1) {
					grh = src->grHandles[cyc + 10];
					AddDrawingBuffer(drb, grh, &tDstd);
				}
				break;
			case '0':
				grh = src->grHandles[cyc + 0];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '1':
				grh = src->grHandles[cyc + 1];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '2':
				grh = src->grHandles[cyc + 2];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '3':
				grh = src->grHandles[cyc + 3];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '4':
				grh = src->grHandles[cyc + 4];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '5':
				grh = src->grHandles[cyc + 5];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '6':
				grh = src->grHandles[cyc + 6];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '7':
				grh = src->grHandles[cyc + 7];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '8':
				grh = src->grHandles[cyc + 8];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			case '9':
				grh = src->grHandles[cyc + 9];
				AddDrawingBuffer(drb, grh, &tDstd);
				break;
			default:
				break;
		}
		tDstd.x += tDstd.w;
	}
	return 1;
}

int AddDrawingBuffer_Slider(DrawingBuf *drb, SRCstruct *src, DSTstruct *dst, Timer *T) {
	DSTdraw tDstd;

	if (src->op2 < 1) return 0;

	tDstd = SetDSTdrawByTime(*dst, GetTimeLapse(dst->timer, T));
	AddDrawingBuffer_Object(drb, src, dst, T, src->sx, src->sy);

	return 1;
}

int AddDrawingBuffer_JudgeCombo(DrawingBuf *drb, SRCstruct *jSrc, DSTstruct *jDst, SRCstruct *cSrc, DSTstruct *cDst, Timer *T, int combo, int optX, int optY) {
	DSTdraw tDstd;
	int digit;
	float pos, posn;

	if (jDst->dstCount <= 0 || jDst->dataSize <= 0) return 0;

	digit = 0;
	if (combo > 0) {
		digit = 1;
		for (int i = combo; i > 9; i /= 10) {
			digit++;
		}
	}

	//op1 : noshift
	pos = 0.0;
	posn = 0.0;
	if (jSrc->op1 == 0 && combo > 0) {
		tDstd = SetDSTdrawByTime(*cDst, GetTimeLapse(jDst->timer, T));
		pos = -(digit * tDstd.w * 0.5);
	}
	else {
		tDstd = SetDSTdrawByTime(*cDst, GetTimeLapse(jDst->timer, T));
		posn = -( (digit-1) * tDstd.w * 0.5);
	}

	AddDrawingBuffer_Object(drb, jSrc, jDst, T, optX + pos, optY);

	if (combo > 0) {
		tDstd = SetDSTdrawByTime(*jDst, GetTimeLapse(jDst->timer, T));
		//tDstd2 = SetDSTdrawByTime(*jDst, GetTimeLapse(jDst->timer, T));
		AddDrawingBuffer_Numbers(drb, cSrc, cDst, T, combo, optX + pos + posn + tDstd.x, optY + tDstd.y);
	}
	return 1;
}


static float skinsizeX, skinsizeY; // FIXME: rename this variable lol this mentally conflicts with En_graphic.h

int LRDrawImg(int *grHandle, DSTdraw *dstD) {
	float x1, y1, x2, y2;
	float rx, ry, rad;
	VECTOR vec1, vec2, vec3, vec4;
	int xs, ys;

	if ((dstD->a < 2) && (dstD->blend != 0)) {
		return 0;
	}
	if ((dstD->blend == 1) && (0xfe < dstD->a)) {
		dstD->blend = 0;
	}
	SetDrawMode(dstD->filter);
	SetDrawBlendMode(dstD->blend, dstD->a);
	SetDrawBright(dstD->r, dstD->g, dstD->b);
	if (dstD->h < 0.0) {
		dstD->h = -dstD->h;
		dstD->y = dstD->y - dstD->h;
	}
	if (dstD->w < 0.0) {
		dstD->w = -dstD->w;
		dstD->x = dstD->x - dstD->w;
	}
	x1 = dstD->x;
	y1 = dstD->y;
	x2 = dstD->w + dstD->x;
	y2 = dstD->y + dstD->h;

	if (dstD->angle != 0.0) {
		rad = (dstD->angle / 360.0) * 6.283185;
		switch (dstD->center) {
		case 1:
			rx = x1;
			ry = y2;
			break;
		case 2:
			rx = (x1 + x2) * 0.5;
			ry = y2;
			break;
		case 3:
			rx = x2; 
			ry = y2;
			break;
		case 4:
			rx = x1;
			ry = (y1 + y2) * 0.5;
			break;
		default:
			rx = (x1 + x2) * 0.5;
			ry = (y1 + y2) * 0.5;
			break;
		case 6:
			rx = x2;
			ry = (y1 + y2) * 0.5;
			break;
		case 7:
			rx = x1;
			ry = y1;
			break;
		case 8:
			rx = (x1 + x2) * 0.5;
			ry = y1;
			break;
		case 9:
			rx = x2;
			ry = y1;
			break;
		}
		vec1.x = x1 - rx;
		vec1.y = y1 - ry;
		VectorRotationZ(&vec1, &vec1, rad);
		vec2.x = x2 - rx;
		vec2.y = y1 - ry;
		VectorRotationZ(&vec2, &vec2, rad);
		vec3.x = x2 - rx;
		vec3.y = y2 - ry;
		VectorRotationZ(&vec3, &vec3, rad);
		vec4.x = x1 - rx;
		vec4.y = y2 - ry;
		VectorRotationZ(&vec4, &vec4, rad);
		if (dstD->h != 0.0 && dstD->w != 0.0 && dstD->time >= 0) {
			DrawModiGraph((vec1.x + rx) * skinsizeX + 0.5f, (vec1.y + ry) * skinsizeY + 0.5f, (vec2.x + rx) * skinsizeX + 0.5f, (vec2.y + ry) * skinsizeY + 0.5f,
				(vec3.x + rx) * skinsizeX + 0.5f, (vec3.y + ry) * skinsizeY + 0.5f, (vec4.x + rx) * skinsizeX + 0.5f, (vec4.y + ry) * skinsizeY + 0.5f, *grHandle, 1);
		}
	}
	else {
		GetGraphSize(*grHandle, &xs, &ys);
		GetTimeWrap();
		if (dstD->isDrawBackbox) {
			DrawBox(x1*skinsizeX + 0.5f, y1*skinsizeY + 0.5f, x2*skinsizeX + 0.5f, y2*skinsizeY + 0.5f, GetColor(0, 0, 0), true);
		}
		DrawExtendGraph(x1*skinsizeX + 0.5f, y1*skinsizeY + 0.5f, x2*skinsizeX + 0.5f, y2*skinsizeY + 0.5f, *grHandle, 1);
	}
	return 1;
}

int GetTextGraphLength(CSTR *str, ImageFont *imF) {
	int totalX = 0;
	if (str->length() == 0) return 0;
	std::u32string u32Str = utf8_to_utf32(str->body);
	for (auto& ch : u32Str) {
		int x = 0, y = 0;
		auto& chTex = imF->chars[ch];
		if (chTex.grHandle == -1) LoadFontCharGraph(imF, ch);
		GetGraphSize(chTex.grHandle != -1 ? chTex.grHandle : imF->chars[U'?'].grHandle, &x, &y);
		totalX += imF->kerning + x;
	}
	return totalX - imF->kerning;
}

void LRDrawText(int* grHandle, DSTdraw *dstd, CSTR *str, ImageFont *imF) {
	if (imF->size <= 0 || dstd->h == 0.0 || dstd->w == 0.0 || str->length() < 1) {		
		if (dstd->h != 0.0 && dstd->w != 0.0 && str->length() > 0 && *grHandle != -1) {
			int size = 0, iDum = 0;
			SetDrawMode(dstd->filter);
			SetDrawBlendMode(dstd->blend, dstd->a);
			SetDrawBright(dstd->r, dstd->g, dstd->b);
			GetFontStateToHandle(0, &size, &iDum, *grHandle);
			double hl = dstd->h / (float)size;
			float width = GetDrawStringWidthToHandle(str->outstr(), str->length(), *grHandle, 0);
			if (width != 0.0) {
				float wl = width > dstd->w ? dstd->w / width : 1.f;
				wl *= hl;
				if (dstd->align == 1) {
					dstd->x = dstd->x - (int)(width*wl*0.5);
				}
				else if (dstd->align == 2) {
					dstd->x = dstd->x - (int)(width*wl);
				}
				GetTimeWrap();
				DrawExtendStringToHandle(dstd->x, dstd->y, wl, hl, str->outstr(), GetColor(dstd->r, dstd->g, dstd->b), *grHandle, 0, 0);
			}
		}
	}
	else {
		SetDrawMode(dstd->filter);
		SetDrawBlendMode(dstd->blend, dstd->a);
		SetDrawBright(dstd->r, dstd->g, dstd->b);
		double hl = dstd->h / (float)imF->size;
		float width = GetTextGraphLength(str, imF);
		if (width != 0.0) {
			float wl = width > dstd->w ? dstd->w / width : 1.f;
			wl *= hl;
			if (dstd->align == 1) {
				dstd->x = dstd->x - (int)(width*wl*0.5);
			}
			else if (dstd->align == 2) {
				dstd->x = dstd->x - (int)(width*wl);
			}
			float wSum = 0.f;
			std::u32string u32Str = utf8_to_utf32(str->body);
			for (auto ch : u32Str) {
				int x = 0, y = 0;
				float xf = 0.f, yf = 0.f;
				auto chTex = imF->chars[ch];
				GetGraphSize(chTex.grHandle, &x, &y);
				xf = x;
				yf = y;
				if (xf <= 0.0) {
					ch = U'?';
					chTex = imF->chars[ch];
					GetGraphSize(chTex.grHandle, &x, &y);
					xf = x;
					yf = y;
				}
				xf *= wl;
				if (ch != U' ' && ch != U'\n' && chTex.grHandle != -1) {
					DrawExtendGraph(dstd->x + wSum + 0.5f, dstd->y + 0.5f, dstd->x + wSum + xf + 0.5f, dstd->y + hl * yf + 0.5f, chTex.grHandle, 1);
				}
				wSum += imF->kerning * wl + xf;
			}
			return;
		}
	}
}

void LRDrawTextInput(int* hFont, DSTdraw *dstd, int* hInput, ImageFont *imgfont) {
	IMEINPUTDATA* pIME;
	CSTR buf(0x401);
	int grLen;
	int len1, len2;
	if (*hInput != -1) {
		GetKeyInputString(buf, *hInput);
		if (imgfont->size < 1) {
			if (dstd->h != 0.0 || dstd->w != 0.0 || *hFont != -1) {
				SetDrawMode(dstd->filter);
				SetDrawBlendMode(0, 0xff);
				SetDrawBright(dstd->r, dstd->g, dstd->b);
				SetKeyInputStringFont(*hFont);
				GetTimeWrap();
				DrawKeyInputString(dstd->x, dstd->y, *hInput);
			}
		}
		else if (dstd->h != 0.0 || dstd->w != 0.0) {
			pIME = (IMEINPUTDATA*)GetIMEInputData();
			dstd->w = skinSizeX;
			LRDrawText(hFont, dstd, &buf, imgfont);
			grLen = 0;
			if (GetKeyInputCursorPosition(*hInput)) {
				CSTR tCstr(buf.left(GetKeyInputCursorPosition(*hInput)));
				grLen = GetTextGraphLength(&tCstr, imgfont);
			}
			if (pIME == NULL)	buf.fillzero();
			else				cstrSprintf(&buf, "%s", pIME->InputString);
			dstd->x += grLen;
			if (buf.length() < 1) {
				DrawBox(dstd->x, dstd->y, dstd->x + 1.0, dstd->y + dstd->h, GetColor(0xff, 0xff, 0xff), 1);
			}
			else {
				for (int i = 0; pIME != 0 && i < pIME->ClauseNum; i++) {
					int pos1 = pIME->ClauseData[i].Position;
					int pos2 = pIME->ClauseData[i].Length + pos1;
					
					if (pos2 <= pos1) break;
					if (pos1) {
						CSTR tCstr(buf.left(pos1));
						pos1 = GetTextGraphLength(&tCstr, imgfont);
					}
					len1 = pos1;
					CSTR tCstr(buf.left(pos2));
					len2 = GetTextGraphLength(&tCstr, imgfont);
					DrawBox(dstd->x + len1 + 1.0, dstd->y, dstd->x + len2 - 1.0, dstd->h + dstd->y, (i == pIME->SelectClause) ? GetColor(255, 0, 0) : GetColor(64, 64, 64), 1);
				}
				LRDrawText(hFont, dstd, &buf, imgfont);
			}
			if (GetIMEInputModeStr(buf) == -1) {
				// DxLib bug: buffer filled with garbage.
				// Reached both on IME errors and when IME is disabled.
				// Especially noticeable with Wine on gamescope.
				buf.fillzero();
			}
			dstd->y = skinSizeY - dstd->h;
			dstd->x = skinSizeX;
			dstd->align = 2;
			LRDrawText(hFont, dstd, &buf, imgfont);
		}
	}
}

ImageFont *ArenaSkinImageFont(skstruct *sk, int fontIndex) {
	if (sk == nullptr || fontIndex < 0 || fontIndex >= sk->num_of_ImageFont) return nullptr;
	if (sk->ImageFonts[fontIndex].size <= 0) return nullptr;
	return &sk->ImageFonts[fontIndex];
}

int ArenaMeasureText(const char *s, int len, int fh, ImageFont *imF) {
	if (s == nullptr || len <= 0) return 0;
	if (imF != nullptr && imF->size > 0) {
		CSTR tmp(s, len);
		return GetTextGraphLength(&tmp, imF);
	}
	return fh != -1 ? GetDrawStringWidthToHandle(s, len, fh) : GetDrawStringWidth(s, len);
}

int ArenaFontPixelH(int fh, ImageFont *imF) {
	if (imF != nullptr && imF->size > 0) return imF->size;
	return fh != -1 ? GetFontSizeToHandle(fh) : 16;
}

void ArenaDrawUtf8(int x, int y, const char *s, int len, int r, int g, int b, int a, int filter, int fh, ImageFont *imF) {
	if (s == nullptr || len <= 0) return;
	if (imF != nullptr && imF->size > 0) {
		CSTR tmp(s, len);
		DSTdraw d{};
		d.x = static_cast<float>(x);
		d.y = static_cast<float>(y);
		d.w = 10000.f;
		d.h = static_cast<float>(imF->size);
		d.a = a < 0 ? 0 : (a > 255 ? 255 : a);
		d.r = r;
		d.g = g;
		d.b = b;
		d.filter = filter;
		d.blend = DX_BLENDMODE_ALPHA;
		d.align = 0;
		int handle = fh;
		LRDrawText(&handle, &d, &tmp, imF);
		return;
	}
	const std::string part(s, static_cast<size_t>(len));
	const int color = GetColor(r, g, b);
	if (fh != -1) DrawStringToHandle(x, y, part.c_str(), color, fh);
	else DrawString(x, y, part.c_str(), color);
}

namespace {

int ArenaStrW(const char *s, int len, int fh, ImageFont *imF) {
	return ArenaMeasureText(s, len, fh, imF);
}

void ArenaDrawStr(int x, int y, const char *s, int len, int r, int g, int b, int a, int filter, int fh, ImageFont *imF) {
	ArenaDrawUtf8(x, y, s, len, r, g, b, a, filter, fh, imF);
}

/** IME candidate list below the field: one page of 9 around the selection, numbered like the OS window. */
void DrawArenaImeCandidates(int x, int y, const ArenaImeView &ime, int fh, ImageFont *imF, int lineH, int filter) {
	constexpr int kPage = 9;
	const int count = static_cast<int>(ime.candidates.size());
	if (count <= 0) return;
	const int sel = ime.selCandidate < 0 ? 0 : (ime.selCandidate >= count ? count - 1 : ime.selCandidate);
	const int first = (sel / kPage) * kPage;
	const int last = first + kPage < count ? first + kPage : count;
	const int rowH = lineH + 4;
	std::vector<std::string> rows;
	int maxW = 0;
	for (int i = first; i < last; ++i) {
		rows.push_back(std::to_string(i - first + 1) + ". " + ime.candidates[static_cast<size_t>(i)]);
		const std::string &r = rows.back();
		maxW = (std::max)(maxW, ArenaStrW(r.c_str(), static_cast<int>(r.size()), fh, imF));
	}
	const int w = maxW + 12;
	const int h = rowH * static_cast<int>(rows.size()) + 4;
	if (x + w > skinSizeX) x = skinSizeX - w;
	if (y + h > skinSizeY) y = skinSizeY - h;
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 235);
	DrawBox(x, y, x + w, y + h, GetColor(12, 12, 20), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
	DrawBox(x, y, x + w, y + h, GetColor(140, 170, 230), FALSE);
	for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
		const int ry = y + 2 + i * rowH;
		const bool hot = first + i == sel;
		if (hot) DrawBox(x + 1, ry, x + w - 1, ry + rowH, GetColor(50, 80, 130), TRUE);
		const std::string &r = rows[static_cast<size_t>(i)];
		ArenaDrawStr(x + 6, ry + 2, r.c_str(), static_cast<int>(r.size()), 235, 235, 240, 255, filter, fh, imF);
	}
}

} // namespace

void LRDrawArenaTextInput(const DSTdraw &dstd, const SRCstruct &src, const ArenaTextInputView &view) {
	const int x = static_cast<int>(dstd.x);
	const int y = static_cast<int>(dstd.y);
	const int w = static_cast<int>(dstd.w);
	const int h = static_cast<int>(dstd.h);
	if (w <= 0 || h <= 0) return;
	const int alpha = dstd.a < 0 ? 0 : (dstd.a > 255 ? 255 : dstd.a);
	const int fh = src.fontHandle;
	ImageFont *imF = view.imgFont;
	const char *text = view.text != nullptr ? view.text : "";
	const bool focused = view.focused;

	SetDrawMode(dstd.filter);
	SetDrawBright(255, 255, 255);
	if (src.op3 == 0) {
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 220 / 255);
		DrawBox(x, y, x + w, y + h, focused ? GetColor(30, 50, 70) : GetColor(15, 15, 22), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
		DrawBox(x, y, x + w, y + h, focused ? GetColor(140, 170, 230) : GetColor(100, 100, 120), FALSE);
	}

	const int len = static_cast<int>(std::strlen(text));
	const int lineH = ArenaFontPixelH(fh, imF);
	const int tx = view.textX;
	const int ty = y + (h - lineH) / 2;
	const int caret = view.caret < 0 ? 0 : (view.caret > len ? len : view.caret);
	const ArenaImeView *ime = focused && view.ime != nullptr && !view.ime->text.empty() ? view.ime : nullptr;

	SetDrawArea(x, y, x + w, y + h);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
	if (focused && view.selEnd > view.selBegin && ime == nullptr) {
		const int sx0 = tx + ArenaStrW(text, view.selBegin, fh, imF);
		const int sx1 = tx + ArenaStrW(text, view.selEnd, fh, imF);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 160 / 255);
		DrawBox(sx0, ty, sx1, ty + lineH, GetColor(60, 110, 200), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
	}
	const int headW = ArenaStrW(text, caret, fh, imF);
	int caretX = tx + headW;
	if (ime == nullptr) {
		ArenaDrawStr(tx, ty, text, len, dstd.r, dstd.g, dstd.b, alpha, dstd.filter, fh, imF);
	} else {
		// Composition inline at the caret: head, composition (underlined, selected clause thick), tail.
		const char *comp = ime->text.c_str();
		const int compLen = static_cast<int>(ime->text.size());
		const int compX = tx + headW;
		const int compW = ArenaStrW(comp, compLen, fh, imF);
		ArenaDrawStr(tx, ty, text, caret, dstd.r, dstd.g, dstd.b, alpha, dstd.filter, fh, imF);
		ArenaDrawStr(compX, ty, comp, compLen, dstd.r, dstd.g, dstd.b, alpha, dstd.filter, fh, imF);
		ArenaDrawStr(compX + compW, ty, text + caret, len - caret, dstd.r, dstd.g, dstd.b, alpha, dstd.filter, fh, imF);
		const int uy = ty + lineH;
		const int underline = GetColor(dstd.r, dstd.g, dstd.b);
		if (ime->clauses.empty()) {
			DrawBox(compX, uy - 1, compX + compW, uy, underline, TRUE);
		} else {
			for (int i = 0; i < static_cast<int>(ime->clauses.size()); ++i) {
				const auto &c = ime->clauses[static_cast<size_t>(i)];
				if (c.first < 0 || c.second <= 0 || c.first + c.second > compLen) continue;
				const int cx0 = compX + ArenaStrW(comp, c.first, fh, imF) + 1;
				const int cx1 = compX + ArenaStrW(comp, c.first + c.second, fh, imF) - 1;
				const int thick = i == ime->selClause ? 2 : 1;
				DrawBox(cx0, uy - thick, cx1, uy, underline, TRUE);
			}
		}
		const int compCaret = ime->caret < 0 ? 0 : (ime->caret > compLen ? compLen : ime->caret);
		caretX = compX + ArenaStrW(comp, compCaret, fh, imF);
	}
	if (focused && (view.caretOn || ime != nullptr)) {
		DrawBox(caretX, ty, caretX + 2, ty + lineH, GetColor(dstd.r, dstd.g, dstd.b), TRUE);
	}
	SetDrawArea(0, 0, skinSizeX, skinSizeY);
	if (ime != nullptr && !ime->candidates.empty()) {
		DrawArenaImeCandidates(caretX, y + h + 2, *ime, fh, imF, lineH, dstd.filter);
	}
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
}

void LRDrawArenaPlayerList(const DSTdraw &dstd, const SRCstruct &src, const ArenaPlayerListView &view) {
	const int x = static_cast<int>(dstd.x);
	const int y = static_cast<int>(dstd.y);
	const int w = view.width > 0 ? view.width : static_cast<int>(dstd.w);
	const int h = static_cast<int>(dstd.h);
	if (w <= 0 || h <= 0 || view.rowH <= 0) return;
	const int pad = src.op2 > 0 ? src.op2 : 0;
	const int alpha = dstd.a < 0 ? 0 : (dstd.a > 255 ? 255 : dstd.a);
	const int fh = src.fontHandle;
	ImageFont *imF = view.imgFont;
	const int rowCount = view.rows != nullptr ? static_cast<int>(view.rows->size()) : 0;
	const int visible = h / view.rowH < 1 ? 1 : h / view.rowH; // at least one row (matches ListVisibleRows)

	SetDrawMode(dstd.filter);
	SetDrawBright(255, 255, 255);
	if (src.op3 == 0) {
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 220 / 255);
		DrawBox(x, y, x + w, y + h, GetColor(12, 12, 18), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
		DrawBox(x, y, x + w, y + h, GetColor(80, 80, 100), FALSE);
	}

	const int lineH = ArenaFontPixelH(fh, imF);
	const int scrollbarW = rowCount > visible ? 4 : 0;
	SetDrawArea(x, y, x + w, y + h);
	for (int i = 0; i < visible; ++i) {
		const int idx = view.firstRow + i;
		if (idx < 0 || idx >= rowCount) break;
		const int ry = y + i * view.rowH;
		if (idx == view.selected) {
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 200 / 255);
			DrawBox(x + 1, ry, x + w - 1 - scrollbarW, ry + view.rowH - 1, GetColor(50, 80, 130), TRUE);
		} else if (idx == view.hover) {
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 120 / 255);
			DrawBox(x + 1, ry, x + w - 1 - scrollbarW, ry + view.rowH - 1, GetColor(45, 45, 60), TRUE);
		}
		const char *text = (*view.rows)[static_cast<size_t>(idx)].c_str();
		const int len = static_cast<int>(std::strlen(text));
		const bool host = view.isHost != nullptr && idx < static_cast<int>(view.isHost->size())
			&& (*view.isHost)[static_cast<size_t>(idx)] != 0;
		const bool drawHost = host && view.hostIcon > 0 && view.hostIconW > 0 && view.hostIconH > 0;
		const int hostGap = drawHost ? 4 : 0;
		const int hostSpan = drawHost ? view.hostIconW + hostGap : 0;
		const int innerW = w - pad * 2 - scrollbarW - hostSpan;
		const int textW = len > 0 ? ArenaMeasureText(text, len, fh, imF) : 0;
		int tx = x + pad + hostSpan;
		if (textW <= innerW) {
			if (src.align == 1) tx = x + pad + hostSpan + (innerW - textW) / 2;
			else if (src.align == 2) tx = x + pad + hostSpan + innerW - textW;
		}
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
		if (drawHost) {
			const int iy = ry + (view.rowH - view.hostIconH) / 2;
			DrawGraph(x + pad, iy, view.hostIcon, TRUE);
		}
		if (len > 0) {
			const int ty = ry + (view.rowH - lineH) / 2;
			ArenaDrawUtf8(tx, ty, text, len, dstd.r, dstd.g, dstd.b, alpha, dstd.filter, fh, imF);
		}
	}
	if (scrollbarW > 0) {
		const int trackX = x + w - scrollbarW - 1;
		const int thumbRaw = h * visible / rowCount;
		const int thumbH = thumbRaw > 8 ? thumbRaw : 8;
		const int maxFirst = rowCount - visible;
		const int thumbY = y + (maxFirst > 0 ? (h - thumbH) * view.firstRow / maxFirst : 0);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 160 / 255);
		DrawBox(trackX, thumbY, trackX + scrollbarW, thumbY + thumbH, GetColor(140, 150, 180), TRUE);
	}
	SetDrawArea(0, 0, skinSizeX, skinSizeY);
	if (view.handleHot) {
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
		DrawBox(x + w - 2, y, x + w + 1, y + h, GetColor(140, 170, 230), TRUE);
	}
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
}

void LRDrawArenaChatLog(const DSTdraw &dstd, const SRCstruct &src, const ArenaChatLogView &view) {
	const int x = static_cast<int>(dstd.x);
	const int y = static_cast<int>(dstd.y);
	const int w = static_cast<int>(dstd.w);
	const int h = static_cast<int>(dstd.h);
	if (w <= 0 || h <= 0 || view.lineH <= 0 || view.lines == nullptr) return;
	const int pad = src.op2 > 0 ? src.op2 : 0;
	const int alpha = dstd.a < 0 ? 0 : (dstd.a > 255 ? 255 : dstd.a);
	const int fh = src.fontHandle;
	ImageFont *imF = view.imgFont;
	const int visible = h / view.lineH < 1 ? 1 : h / view.lineH; // at least one line (matches ListVisibleRows)

	SetDrawMode(dstd.filter);
	SetDrawBright(255, 255, 255);
	if (src.op3 == 0) {
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 220 / 255);
		DrawBox(x, y, x + w, y + h, GetColor(10, 10, 14), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
		DrawBox(x, y, x + w, y + h, GetColor(80, 80, 100), FALSE);
	}
	const int fontH = ArenaFontPixelH(fh, imF);
	SetDrawArea(x, y, x + w, y + h);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
	for (size_t i = 0; i < view.lines->size() && static_cast<int>(i) < visible; ++i) {
		const char *text = (*view.lines)[i].c_str();
		if (text[0] == '\0') continue;
		const int len = static_cast<int>(std::strlen(text));
		const int ty = y + static_cast<int>(i) * view.lineH + (view.lineH - fontH) / 2;
		ArenaDrawUtf8(x + pad, ty, text, len, dstd.r, dstd.g, dstd.b, alpha, dstd.filter, fh, imF);
	}
	if (view.totalLines > visible && visible > 0) {
		const int trackX = x + w - 5;
		const int thumbRaw = h * visible / view.totalLines;
		const int thumbH = thumbRaw > 8 ? thumbRaw : 8;
		const int maxFirst = view.totalLines - visible;
		const int thumbY = y + (maxFirst > 0 ? (h - thumbH) * view.firstLine / maxFirst : 0);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 160 / 255);
		DrawBox(trackX, thumbY, trackX + 4, thumbY + thumbH, GetColor(140, 150, 180), TRUE);
	}
	SetDrawArea(0, 0, skinSizeX, skinSizeY);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
}

namespace {

int GraphCrop(int base, const openlr2::arena_graph_atlas::Rect &r) {
	if (base < 0 || r.w <= 0 || r.h <= 0) return -1;
	return DerivationGraph(r.x, r.y, r.w, r.h, base);
}

void GraphFreeChrome(ArenaGraphChrome &c) {
	const int hs[] = {
		c.digitsY, c.digitsW, c.digitsPg, c.digitsGr, c.digitsGd,
		c.hdr[0], c.hdr[1], c.hdr[2], c.hdr[3], c.hdr[4], c.hdr[5], c.hdr[6], c.hdr[7],
		c.rankA, c.rankAA, c.rankAAA, c.lblOption, c.lblGauge,
		c.opt[1], c.opt[2], c.opt[3], c.opt[4], c.opt[5],
		c.gauge[0], c.gauge[1], c.gauge[2], c.gauge[3], c.gauge[4], c.gauge[5],
	};
	for (int h : hs) {
		if (h > 0) DeleteGraph(h);
	}
	c = {};
}

/** Digits are pre-colored in the atlas — draw 1:1 (caller sets DST filter like normal skin draws). */
void ArenaDrawDigitStrip(int strip, const char *glyphs, int cellW, int cellH, int x, int y, const char *text) {
	if (strip < 0 || glyphs == nullptr || text == nullptr || cellW <= 0 || cellH <= 0) return;
	for (const char *p = text; *p; ++p) {
		const char *g = std::strchr(glyphs, *p);
		if (g == nullptr) continue;
		const int idx = static_cast<int>(g - glyphs);
		DrawRectGraph(x, y, idx * cellW, 0, cellW, cellH, strip, TRUE, FALSE);
		x += cellW;
	}
}

void ArenaDrawGraphImage(int handle, int x, int y, int alpha) {
	if (handle < 0) return;
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
	DrawGraph(x, y, handle, TRUE);
}

} // namespace

const ArenaGraphChrome *ArenaEnsureGraphChrome(skstruct *sk) {
	namespace ag = openlr2::arena_graph_atlas;
	static ArenaGraphChrome chrome{};
	static int cachedBase = -2;
	if (sk == nullptr) return nullptr;
	const int base = (sk->count > ag::kGraphImageIndex) ? sk->GrHandle[ag::kGraphImageIndex] : -1;
	if (base == cachedBase && chrome.valid) return &chrome;
	GraphFreeChrome(chrome);
	cachedBase = base;
	if (base < 0) return &chrome;
	chrome.cellW = ag::kDigitCellW;
	chrome.cellH = ag::kDigitCellH;
	chrome.digitsY = GraphCrop(base, ag::k_digits_y);
	chrome.digitsW = GraphCrop(base, ag::k_digits_w);
	chrome.digitsPg = GraphCrop(base, ag::k_digits_pg);
	chrome.digitsGr = GraphCrop(base, ag::k_digits_gr);
	chrome.digitsGd = GraphCrop(base, ag::k_digits_gd);
	chrome.hdr[0] = GraphCrop(base, ag::k_hdr_player);
	chrome.hdr[1] = GraphCrop(base, ag::k_hdr_ex);
	chrome.hdr[2] = GraphCrop(base, ag::k_hdr_rate);
	chrome.hdr[3] = GraphCrop(base, ag::k_hdr_bp);
	chrome.hdr[4] = GraphCrop(base, ag::k_hdr_pg);
	chrome.hdr[5] = GraphCrop(base, ag::k_hdr_gr);
	chrome.hdr[6] = GraphCrop(base, ag::k_hdr_gd);
	chrome.hdr[7] = GraphCrop(base, ag::k_hdr_bdpr);
	chrome.rankA = GraphCrop(base, ag::k_rank_a);
	chrome.rankAA = GraphCrop(base, ag::k_rank_aa);
	chrome.rankAAA = GraphCrop(base, ag::k_rank_aaa);
	chrome.lblOption = GraphCrop(base, ag::k_lbl_option);
	chrome.lblGauge = GraphCrop(base, ag::k_lbl_gauge);
	chrome.opt[1] = GraphCrop(base, ag::k_opt_mirror);
	chrome.opt[2] = GraphCrop(base, ag::k_opt_random);
	chrome.opt[3] = GraphCrop(base, ag::k_opt_sran);
	chrome.opt[4] = GraphCrop(base, ag::k_opt_hran);
	chrome.opt[5] = GraphCrop(base, ag::k_opt_allscr);
	chrome.gauge[0] = GraphCrop(base, ag::k_gauge_groove);
	chrome.gauge[1] = GraphCrop(base, ag::k_gauge_hard);
	chrome.gauge[2] = GraphCrop(base, ag::k_gauge_hazard);
	chrome.gauge[3] = GraphCrop(base, ag::k_gauge_easy);
	chrome.gauge[4] = GraphCrop(base, ag::k_gauge_pattack);
	chrome.gauge[5] = GraphCrop(base, ag::k_gauge_gattack);
	chrome.valid = chrome.digitsY > 0 && chrome.digitsW > 0;
	return &chrome;
}

void LRDrawArenaGraph(const DSTdraw &dstd, const SRCstruct &src, const ArenaGraphView &view) {
	namespace ag = openlr2::arena_graph_atlas;
	const int x = static_cast<int>(dstd.x);
	const int y = static_cast<int>(dstd.y);
	const int w = (view.part == 0 && view.width > 0) ? view.width : static_cast<int>(dstd.w);
	const int h = static_cast<int>(dstd.h);
	if (w <= 0 || h <= 0) return;
	const int pad = src.op2 > 0 ? src.op2 : 0;
	const int alpha = dstd.a < 0 ? 0 : (dstd.a > 255 ? 255 : dstd.a);
	const int fh = src.fontHandle;
	ImageFont *imF = view.imgFont;
	const ArenaGraphChrome *chrome = view.chrome;
	const int digitH = chrome != nullptr && chrome->valid ? chrome->cellH : ArenaFontPixelH(fh, imF);
	const int nameH = ArenaFontPixelH(fh, imF);
	const auto drawName = [&](int tx, int ty, const char *s) {
		if (s == nullptr || s[0] == '\0') return;
		ArenaDrawUtf8(tx, ty, s, static_cast<int>(std::strlen(s)), dstd.r, dstd.g, dstd.b, alpha, dstd.filter, fh, imF);
	};

	SetDrawMode(dstd.filter);
	SetDrawBright(255, 255, 255);
	if (src.op3 == 0 && view.part != 2) {
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 220 / 255);
		DrawBox(x, y, x + w, y + h, GetColor(12, 12, 18), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
		DrawBox(x, y, x + w, y + h, GetColor(80, 80, 100), FALSE);
	}
	SetDrawArea(x, y, x + w, y + h);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);

	if (view.part == 0) {
		const int n = view.bars != nullptr ? static_cast<int>(view.bars->size()) : 0;
		if (n == 0) {
			// Empty hint is skin IMAGE (1001+1006).
		} else {
			int topH = digitH + 4;
			int bottomNameH = nameH + 4;
			if (h - topH - bottomNameH < 8) topH = bottomNameH = 0;
			const int plotX = x;
			const int plotY = y + topH;
			const int plotH = h - topH - bottomNameH;
			const int plotBottom = plotY + plotH;
			const int axisMax = view.axisMax > 0 ? view.axisMax : 1;
			if (view.tab == 0 && view.maxEx > 0) {
				const int ranks[] = {
					static_cast<int>(std::ceil(view.maxEx * 0.666)),
					static_cast<int>(std::ceil(view.maxEx * 0.777)),
					static_cast<int>(std::ceil(view.maxEx * 0.888)),
				};
				const int rankH[] = {
					chrome != nullptr ? chrome->rankA : -1,
					chrome != nullptr ? chrome->rankAA : -1,
					chrome != nullptr ? chrome->rankAAA : -1,
				};
				for (int i = 0; i < 3; ++i) {
					const int yy = plotBottom - static_cast<int>(static_cast<long long>(ranks[i]) * plotH / view.maxEx);
					DrawLine(plotX, yy, plotX + w, yy, GetColor(60, 60, 80));
					if (rankH[i] > 0) {
						int iw = 0, ih = 0;
						GetGraphSize(rankH[i], &iw, &ih);
						ArenaDrawGraphImage(rankH[i], plotX + 2, yy - ih, alpha);
					}
				}
			}
			const int barW = std::max(18, std::min(48, (w - 20) / std::max(1, n)));
			for (int i = 0; i < n; ++i) {
				const ArenaGraphBar &bar = (*view.bars)[static_cast<size_t>(i)];
				const int bx = plotX + 16 + i * (barW + 8);
				if (bx >= x + w) break;
				int bh = static_cast<int>(static_cast<long long>(bar.value) * plotH / axisMax);
				bh = std::max(2, std::min(plotH, bh));
				DrawBox(bx, plotBottom - bh, bx + barW, plotBottom, GetColor(80, 140, 220), TRUE);
				char num[32];
				std::snprintf(num, sizeof(num), "%d", bar.value);
				if (chrome != nullptr && chrome->valid) {
					ArenaDrawDigitStrip(chrome->digitsY, ag::kDigitsYGlyphs, chrome->cellW, chrome->cellH,
						bx, plotBottom - bh - digitH - 2, num);
				}
				drawName(bx, plotBottom + 4, bar.name.c_str());
			}
		}
	} else if (view.part == 1) {
		const int rowH = view.rowH > 0 ? view.rowH : nameH + 4;
		const int rowCount = view.rows != nullptr ? static_cast<int>(view.rows->size()) : 0;
		const int bodyH = h - rowH;
		int visible = bodyH / rowH;
		if (visible < 1) visible = 1;
		const int scrollbarW = rowCount > visible ? 4 : 0;
		const int innerW = std::max(1, w - pad * 2 - scrollbarW);
		const int colX[8] = {0, 120, 170, 240, 280, 320, 360, 400};
		const auto cx = [&](int c) { return x + pad + colX[c] * innerW / 480; };
		if (chrome != nullptr && chrome->valid) {
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
			const int hdrY = y + (rowH - 16) / 2;
			for (int c = 0; c < 8; ++c) {
				if (chrome->hdr[c] > 0) ArenaDrawGraphImage(chrome->hdr[c], cx(c), hdrY, alpha);
			}
		}
		for (int i = 0; i < visible; ++i) {
			const int idx = view.firstRow + i;
			if (idx < 0 || idx >= rowCount) break;
			const ArenaGraphRow &r = (*view.rows)[static_cast<size_t>(idx)];
			const int ty = y + rowH + i * rowH + (rowH - digitH) / 2;
			const int nameTy = y + rowH + i * rowH + (rowH - nameH) / 2;
			char buf[64];
			drawName(cx(0), nameTy, r.name.c_str());
			if (chrome == nullptr || !chrome->valid) continue;
			std::snprintf(buf, sizeof(buf), "%d", r.ex);
			ArenaDrawDigitStrip(chrome->digitsW, ag::kDigitsWGlyphs, chrome->cellW, chrome->cellH, cx(1), ty, buf);
			std::snprintf(buf, sizeof(buf), "%.2f%%", r.ratePercent);
			ArenaDrawDigitStrip(chrome->digitsW, ag::kDigitsWGlyphs, chrome->cellW, chrome->cellH, cx(2), ty, buf);
			std::snprintf(buf, sizeof(buf), "%d", r.bp);
			ArenaDrawDigitStrip(chrome->digitsW, ag::kDigitsWGlyphs, chrome->cellW, chrome->cellH, cx(3), ty, buf);
			std::snprintf(buf, sizeof(buf), "%d", r.pgreat);
			ArenaDrawDigitStrip(chrome->digitsPg > 0 ? chrome->digitsPg : chrome->digitsY, ag::kDigitsYGlyphs,
				chrome->cellW, chrome->cellH, cx(4), ty, buf);
			std::snprintf(buf, sizeof(buf), "%d", r.great);
			ArenaDrawDigitStrip(chrome->digitsGr > 0 ? chrome->digitsGr : chrome->digitsY, ag::kDigitsYGlyphs,
				chrome->cellW, chrome->cellH, cx(5), ty, buf);
			std::snprintf(buf, sizeof(buf), "%d", r.good);
			ArenaDrawDigitStrip(chrome->digitsGd > 0 ? chrome->digitsGd : chrome->digitsY, ag::kDigitsYGlyphs,
				chrome->cellW, chrome->cellH, cx(6), ty, buf);
			std::snprintf(buf, sizeof(buf), "%d/%d", r.bad, r.poor);
			ArenaDrawDigitStrip(chrome->digitsW, ag::kDigitsWGlyphs, chrome->cellW, chrome->cellH, cx(7), ty, buf);
		}
		if (scrollbarW > 0) {
			const int trackY = y + rowH;
			const int trackH = h - rowH;
			const int trackX = x + w - scrollbarW - 1;
			const int thumbRaw = trackH * visible / rowCount;
			const int thumbH = thumbRaw > 8 ? thumbRaw : 8;
			const int maxFirst = rowCount - visible;
			const int thumbY = trackY + (maxFirst > 0 ? (trackH - thumbH) * view.firstRow / maxFirst : 0);
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 160 / 255);
			DrawBox(trackX, thumbY, trackX + scrollbarW, thumbY + thumbH, GetColor(140, 150, 180), TRUE);
		}
	} else if (view.footerValid && chrome != nullptr && chrome->valid) {
		int tx = x + pad;
		const int ty = y + (h - 16) / 2;
		if (view.footerOption >= 1 && view.footerOption <= 5 && chrome->opt[view.footerOption] > 0) {
			ArenaDrawGraphImage(chrome->lblOption, tx, ty, alpha);
			int iw = 0, ih = 0;
			GetGraphSize(chrome->lblOption, &iw, &ih);
			tx += iw + 4;
			ArenaDrawGraphImage(chrome->opt[view.footerOption], tx, ty, alpha);
			GetGraphSize(chrome->opt[view.footerOption], &iw, &ih);
			tx += iw + 10;
		}
		if (view.footerGauge <= 5 && chrome->gauge[view.footerGauge] > 0) {
			ArenaDrawGraphImage(chrome->lblGauge, tx, ty, alpha);
			int iw = 0, ih = 0;
			GetGraphSize(chrome->lblGauge, &iw, &ih);
			tx += iw + 4;
			ArenaDrawGraphImage(chrome->gauge[view.footerGauge], tx, ty, alpha);
		}
	}

	SetDrawArea(0, 0, skinSizeX, skinSizeY);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
	SetDrawBright(255, 255, 255);
}

int sortDST(const void *a, const void *b) {
	DSTdraw &aa = *(DSTdraw*)a;
	DSTdraw &bb = *(DSTdraw*)b;
	return aa.sortID - bb.sortID;
}

int LRDraw(DrawingBuf *drBuf, TextStruct *txt, SONGSELECT *sSel, skstruct *sks, int targetBufNum, int x, int y) {
	DSTdraw &draw = drBuf->dstd[targetBufNum];

	if (drBuf->isDisabled) return 0;
	if (targetBufNum == 0) qsort(drBuf->dstd, drBuf->count, sizeof(DSTdraw), sortDST);
	if (drBuf->count <= targetBufNum) return -1;
	
	skinsizeX = sks->adjust.rate_x / 100.0;
	skinsizeY = sks->adjust.rate_y / 100.0;

	draw.x += sks->adjust.shift_x + x;
	draw.y += sks->adjust.shift_y + y;
	if (draw.fontHandle == -1) {
		if (draw.grHandle != -1) {
			if (0 <= draw.subHandle && draw.subHandle < 20 && drBuf->isHidSud[draw.subHandle] > 0) {
				SetDrawArea(0, drBuf->top[draw.subHandle], skinSizeX, drBuf->bottom[draw.subHandle]);
			}
			LRDrawImg(&draw.grHandle, &draw);
			if (0 <= draw.subHandle && draw.subHandle < 20 && drBuf->isHidSud[draw.subHandle] > 0) {
				SetDrawArea(0, 0, skinSizeX, skinSizeY);
			}
			return 1;
		}
	}
	else if (draw.grHandle != -1) return 1;
	//if (draw.subHandle == -1) return 1; //DEBUG : this line is not in original
	if (draw.fontHandle != -1) {
		if (draw.subHandle >= 10000) {
			if (sSel->filter.disableSubtitle) {
				LRDrawText(&draw.fontHandle, &draw, &sSel->bmsList[draw.subHandle - 10000].title, &sks->ImageFonts[(int)draw.angle]);
			}
			else {
				LRDrawText(&draw.fontHandle, &draw, &sSel->bmsList[draw.subHandle - 10000].fulltitle, &sks->ImageFonts[(int)draw.angle]);
			}
		}
		else if (draw.subHandle >= 1000) {
			LRDrawText(&draw.fontHandle, &draw, &txt->readme.body[draw.subHandle - 1000], &sks->ImageFonts[(int)draw.angle]);
		}
		else if (txt->st_text_num == draw.subHandle) {
			LRDrawTextInput(&draw.fontHandle, &draw, &txt->hKeyInput, &sks->ImageFonts[(int)draw.angle]);
		}
		else {
			CSTR a = GetStringFromArray(draw.subHandle, txt->objectStr);
			LRDrawText(&draw.fontHandle, &draw, &a, &sks->ImageFonts[(int)draw.angle]);
		}
	}

	return 1;
}

int DrawBGA(int grHandle){
	int TransFlag;
	int grW;
	int grH;
	float tgX;
	float tgW;
	float tgH;

	GetGraphSize(grHandle, &grW, &grH);
	tgX = 0.0;
	tgW = 256.0;
	tgH = 256.0;
	if (grW < 256) {
		tgX = (256.0 - (float)grW) * 0.5;;
		tgW = (float)grW * 256.0 / 256.0;
	}
	if (grH < 256) {
		tgH = (float)grH * 256.0 / 256.0;
	}
	TransFlag = 1;
	DrawExtendGraph(tgX, 0, tgX + tgW, tgH + 0.0, grHandle, TransFlag);
	return 1;
}
