#pragma once

#include "structure.h"

//DrawingBuf collects what will be drawn
int InitDrawingBuffer(DrawingBuf * drb);
int AllocDrawingBuffer(DrawingBuf * drb);
int ReallocDrawingBuffer(DrawingBuf * drb);

//calc draw position
DSTdraw DSTDbyTime(DSTdraw * dstd1, DSTdraw * dstd2, double t1, double t2, double tO);
DSTdraw SetDSTdrawByTime(DSTstruct dst, double time);

//skinobj into DrawingBuf
int GetSRCcycleNow(SRCstruct src, double time);

int AddDrawingBufferT(DrawingBuf * drb, int grHandle, DSTdraw * dstd);
int AddDrawingBuffer_Text(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T);
int AddDrawingBuffer_TextXY(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, int handle, int x, int y);

int AddDrawingBuffer(DrawingBuf * drb, int grHandle, DSTdraw * dstd);
int AddDrawingBuffer_BarGraph(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, double min, double max, double val);
int AddDrawingBuffer_Image(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T);
int AddDrawingBuffer_OnMouse(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, inputStructure * input, int panel);
int AddDrawingBuffer_LN(DrawingBuf * drb, SRCstruct * srcLs, SRCstruct * srcLe, SRCstruct * srcLb, DSTstruct * dst, Timer * T, float shiftX, float shiftY, float longY, float sizeX, float sizeY, int active);
int AddDrawingBuffer_PlayArea(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, float shiftX, float shiftY, int alpha, float sizeX, float sizeY, char flag);
int AddDrawingBuffer_Gauge(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, int hp, char isSurvival);
int AddDrawingBuffer_BGA(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, int grHandle, char flag);
int AddDrawingBuffer_Scratch(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, int angle);
int AddDrawingBuffer_Image2(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T);
int AddDrawingBuffer_Object(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, int x, int y);
int AddDrawingBuffer_ObjectAlpha(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, int x, int y, int a);
int AddDrawingBuffer_EventLoading(DrawingBuf * drb, int grHandle, DSTstruct * dst, Timer * T, int x, int y);
int AddDrawingBuffer_Lunaris(DrawingBuf * drb, SRCstruct * src, DSTdraw * dstd, Timer * T);
int AddDrawingBuffer_Numbers(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T, int number, int x, int y);
int AddDrawingBuffer_Slider(DrawingBuf * drb, SRCstruct * src, DSTstruct * dst, Timer * T);
int AddDrawingBuffer_JudgeCombo(DrawingBuf * drb, SRCstruct * jSrc, DSTstruct * jDst, SRCstruct * cSrc, DSTstruct * cDst, Timer * T, int combo, int optX, int optY);

//DrawingBuf to backscreen (later ScreenFlip() will push backscreen into screen)
int LRDrawImg(int * grHandle, DSTdraw * dstD);

bool IsMultibyte(byte ch);
int GetTextGraphLength(CSTR * str, ImageFont * imF);
void LRDrawText(int * grHandle, DSTdraw * dstd, CSTR * str, ImageFont * imF);
void LRDrawTextInput(int * hFont, DSTdraw * dstd, int * hInput, ImageFont * imgfont);

/** Active #LR2FONT for a skin font index, or nullptr when missing / size 0 (TTF fallback). */
ImageFont * ArenaSkinImageFont(skstruct * sk, int fontIndex);
/** Pixel width of UTF-8 `s[0..len)`. ImageFont when active, else DxLib fontHandle. */
int ArenaMeasureText(const char * s, int len, int fh, ImageFont * imF);
/** Line height in pixels for layout (ImageFont `#S` size, else GetFontSizeToHandle). */
int ArenaFontPixelH(int fh, ImageFont * imF);
/** Draw UTF-8 at (x,y). Uses ImageFont glyphs when `imF->size > 0`, else DxLib. */
void ArenaDrawUtf8(int x, int y, const char * s, int len, int r, int g, int b, int a, int filter, int fh, ImageFont * imF);
/** IME composition shown at the caret of the focused Arena text field (byte offsets into `text`). */
struct ArenaImeView {
	std::string text;
	int caret = 0;
	std::vector<std::pair<int, int>> clauses; /* (offset, length) */
	int selClause = -1;
	std::vector<std::string> candidates;
	int selCandidate = 0;
};
/** State for LRDrawArenaTextInput (the caller resolved focus, caret, selection and horizontal scroll). */
struct ArenaTextInputView {
	const char * text = "";
	bool focused = false;
	bool caretOn = false;
	int textX = 0;    /* screen x of byte 0 of `text` (alignment / scroll applied) */
	int caret = 0;    /* byte offset */
	int selBegin = 0; /* byte range; empty = no selection */
	int selEnd = 0;
	const ArenaImeView * ime = nullptr; /* focused field with a non-empty composition only */
	ImageFont * imgFont = nullptr; /* #LR2FONT for src.cycle; null → DxLib TTF */
};
/**
 * Arena #SRC_ARENA_TEXTINPUT: box + UTF-8 text clipped to the DST rect + selection + blinking caret when focused;
 * an IME composition is drawn inline at the caret (clauses underlined) with its candidate list below the field.
 * `dstd` is already offset into screen space. src: cycle=font index, fontHandle, align, op2=padding,
 * op3=boxstyle (0 box, 1 none).
 */
void LRDrawArenaTextInput(const DSTdraw & dstd, const SRCstruct & src, const ArenaTextInputView & view);

/** Row data for LRDrawArenaPlayerList (screen-space; the caller resolved scroll / hover / width). */
struct ArenaPlayerListView {
	const std::vector<std::string> * rows = nullptr; /* UTF-8 labels, all rows */
	const std::vector<char> * isHost = nullptr;      /* parallel to rows; non-zero = draw host icon */
	int firstRow = 0;
	int rowH = 20;
	int width = 0;      /* effective width (override or DST w) */
	int selected = -1;  /* absolute row index */
	int hover = -1;     /* absolute row index */
	bool handleHot = false; /* cursor over / dragging the right-edge resize handle */
	int hostIcon = -1;  /* DerivationGraph handle; <0 = text `*` prefix only */
	int hostIconW = 0;
	int hostIconH = 0;
	ImageFont * imgFont = nullptr;
};
/**
 * Arena #SRC_ARENA_PLAYERLIST: box, visible rows (clipped to the DST rect height), selection / hover highlight,
 * scrollbar when rows overflow, resize handle on the right edge. src: cycle=font, fontHandle, align, op2=pad,
 * op3=boxstyle (0 box, 1 none). Optional host icon from ParseSrcPlayerList trailing IMAGE crop.
 */
void LRDrawArenaPlayerList(const DSTdraw & dstd, const SRCstruct & src, const ArenaPlayerListView & view);

/** Row data for LRDrawArenaChatLog (the caller wrapped the log and resolved scroll). */
struct ArenaChatLogView {
	const std::vector<std::string> * lines = nullptr; /* UTF-8 wrapped visual lines: only the visible slice */
	int totalLines = 0;  /* all wrapped lines (scrollbar maths) */
	int firstLine = 0;   /* absolute index of lines[0] */
	int lineH = 16;
	ImageFont * imgFont = nullptr;
};
/**
 * Arena #SRC_ARENA_CHATLOG: box, the visible slice of wrapped lines (clipped to the DST rect), scrollbar when
 * the log overflows. src: cycle=font, fontHandle, op1=lineH, op2=pad, op3=boxstyle (0 box, 1 none).
 */
void LRDrawArenaChatLog(const DSTdraw & dstd, const SRCstruct & src, const ArenaChatLogView & view);

/** One bar of the Arena graph plot (peers already sorted for the active tab). */
struct ArenaGraphBar {
	std::string name;
	int value = 0;
};
/** One Details row of the Arena graph (peers already sorted for the active tab). */
struct ArenaGraphRow {
	std::string name;
	int ex = 0;
	float ratePercent = 0.f;
	int bp = 0;
	int pgreat = 0;
	int great = 0;
	int good = 0;
	int bad = 0;
	int poor = 0;
};
/** graph.png chrome crops (#IMAGE 1). Nicknames stay font; numbers/labels use these strips. */
struct ArenaGraphChrome {
	int digitsY = -1;  /* bar values 0-9 (yellow) */
	int digitsW = -1;  /* white 0-9.%/ */
	int digitsPg = -1; /* yellow PG */
	int digitsGr = -1; /* green GR */
	int digitsGd = -1; /* blue GD */
	int cellW = 10;
	int cellH = 16;
	int hdr[8]{}; /* Player EX Rate BP PG GR GD BD/PR — 1:1, never stretch */
	int rankA = -1;
	int rankAA = -1;
	int rankAAA = -1;
	int lblOption = -1;
	int lblGauge = -1;
	int opt[6]{};   /* [0] unused; [1..5] MIRROR..ALLSCR */
	int gauge[6]{}; /* [0..5] GROOVE..G-ATTACK */
	bool valid = false;
};
/** Build / refresh chrome from sk->GrHandle[graph image]. Safe to call every frame (cached). */
const ArenaGraphChrome * ArenaEnsureGraphChrome(skstruct * sk);
/** View for LRDrawArenaGraph (screen-space; the caller sorted peers, picked the axis and resolved width / scroll). */
struct ArenaGraphView {
	int part = 0;      /* 0 bars, 1 details, 2 footer (arena_skin::GraphPart) */
	int tab = 0;       /* 0 Score (EX), 1 BP, 2 MAX COMBO */
	int width = 0;     /* bars: effective width (arena_skin::GraphWidth); 0 = DST w */
	const std::vector<ArenaGraphBar> * bars = nullptr;
	int axisMax = 1;   /* bars: value that fills the plot */
	int maxEx = 0;     /* bars, Score tab: chart max EX for the A / AA / AAA guides (0 = none) */
	const std::vector<ArenaGraphRow> * rows = nullptr;
	int firstRow = 0;  /* details: first visible row */
	int rowH = 16;     /* details: row height (header row uses the same) */
	std::string text;  /* unused for footer when chrome is valid (legacy empty-bars notice) */
	unsigned footerOption = 0; /* 0 = hide Option chip; 1..5 = MIRROR..ALLSCR */
	unsigned footerGauge = 0;  /* 0..5 = GROOVE..G-ATTACK */
	bool footerValid = false;
	ImageFont * imgFont = nullptr; /* nicknames only */
	const ArenaGraphChrome * chrome = nullptr;
};
/**
 * Arena #SRC_ARENA_GRAPH: bars (guides, values, names), Details table (header + clipped rows + scrollbar) or footer
 * line. src: cycle=font, fontHandle, st=part, op1=rowH, op2=pad, op3=boxstyle (0 box, 1 none), op4=colW, op5=minW.
 * DST r/g/b = nickname colour. Numbers/labels come from graph.png chrome.
 */
void LRDrawArenaGraph(const DSTdraw & dstd, const SRCstruct & src, const ArenaGraphView & view);

int sortDST(const void * a, const void * b);
int LRDraw(DrawingBuf * drBuf, TextStruct * txt, SONGSELECT * sSel, skstruct * sks, int targetBufNum, int x, int y);

int DrawBGA(int grHandle);
