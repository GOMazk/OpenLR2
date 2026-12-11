#include "arena_skin_objects.h"

#include "En_graphic.h"
#include "En_timer.h"
#include "LR2_arena.h"
#include "LR2_skindraw.h"
#include "LR2_skinobject.h"
#include "arena_gui_util.h"
#include "arena_overlay.h"
#include "structure.h"

#include <DxLib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace openlr2::arena_skin {
namespace {

FocusField gFocus = FocusField::None;

// UTF-8 sequence assembler for DxLib's byte-at-a-time char queue (SetUseCharCodeFormat UTF-8).
unsigned char gPending[4]{};
int gPendingLen = 0;
int gPendingNeed = 0;

SkinObject& Objects(skstruct* sk) { return sk->arenaTextInput; }
const SkinObject& Objects(const skstruct* sk) { return sk->arenaTextInput; }

/** Validate one complete UTF-8 sequence (rejects overlong, surrogates, > U+10FFFF). */
bool SeqValid(const unsigned char* p, int len) {
	if (len == 1) return p[0] < 0x80;
	if (len == 2) return p[0] >= 0xC2 && p[0] <= 0xDF && (p[1] & 0xC0) == 0x80;
	if (len == 3) {
		if ((p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80) return false;
		if (p[0] == 0xE0) return p[1] >= 0xA0;
		if (p[0] == 0xED) return p[1] <= 0x9F;
		return p[0] >= 0xE0 && p[0] <= 0xEF;
	}
	if (len == 4) {
		if ((p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80 || (p[3] & 0xC0) != 0x80) return false;
		if (p[0] == 0xF0) return p[1] >= 0x90;
		if (p[0] == 0xF4) return p[1] <= 0x8F;
		return p[0] >= 0xF1 && p[0] <= 0xF3;
	}
	return false;
}

int LeadLen(unsigned char b) {
	if (b < 0x80) return 1;
	if (b >= 0xC2 && b <= 0xDF) return 2;
	if (b >= 0xE0 && b <= 0xEF) return 3;
	if (b >= 0xF0 && b <= 0xF4) return 4;
	return 0;
}

bool KindBuffer(const TextBuffers& b, int kind, char*& buf, std::size_t& cap) {
	switch (kind) {
	case static_cast<int>(TextKind::RoomId): buf = b.roomId; cap = b.roomCap; break;
	case static_cast<int>(TextKind::LanHost): buf = b.lanHost; cap = b.lanHostCap; break;
	case static_cast<int>(TextKind::LanUser): buf = b.lanUser; cap = b.lanUserCap; break;
	case static_cast<int>(TextKind::Chat): buf = b.chat; cap = b.chatCap; break;
	default: return false;
	}
	return buf != nullptr && cap >= 2;
}

// Caret / selection of the focused field: byte offsets into its UTF-8 buffer (anchor == caret: no selection).
FocusField gEditFocus = FocusField::None; // field the caret belongs to; a focus change puts the caret at the end
int gCaret = 0;
int gAnchor = 0;
int gScrollX = 0; // px the focused field's text is shifted left (keeps the caret in view)
bool gDragSelect = false;

// IME (I7). DxLib hides the OS composition / candidate windows, so the snapshot is drawn by DrawTextInputs.
bool gImeOn = false;
bool gImeHadComp = false; // composition was non-empty last frame
bool gImeBusy = false;    // composition this or last frame: arrows / Delete belong to the IME
ArenaImeView gIme;

/** Edge + OS-like auto-repeat for the caret keys (DirectInput state; inputID cannot tell held from released). */
struct RepeatKey {
	int key;
	bool down;
	int nextMs;
};
RepeatKey gRepeat[] = {
	{KEY_INPUT_LEFT, false, 0}, {KEY_INPUT_RIGHT, false, 0}, {KEY_INPUT_HOME, false, 0},
	{KEY_INPUT_END, false, 0},  {KEY_INPUT_DELETE, false, 0},
};
constexpr int kRepeatDelayMs = 400;
constexpr int kRepeatRateMs = 35;

bool RepeatFire(RepeatKey& k, int nowMs) {
	const bool down = CheckHitKey(k.key) != 0;
	bool fire = false;
	if (down && !k.down) {
		fire = true;
		k.nextMs = nowMs + kRepeatDelayMs;
	} else if (down && nowMs - k.nextMs >= 0) {
		fire = true;
		k.nextMs = nowMs + kRepeatRateMs;
	}
	k.down = down;
	return fire;
}

bool ShiftHeld() { return CheckHitKey(KEY_INPUT_LSHIFT) != 0 || CheckHitKey(KEY_INPUT_RSHIFT) != 0; }

bool IsCont(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

int SnapBoundary(const char* s, int pos, int n) {
	pos = std::clamp(pos, 0, n);
	while (pos > 0 && pos < n && IsCont(s[pos])) --pos;
	return pos;
}

int SelMin() { return gCaret < gAnchor ? gCaret : gAnchor; }
int SelMax() { return gCaret < gAnchor ? gAnchor : gCaret; }
bool HasSel() { return gCaret != gAnchor; }

/** Re-bind the caret to the focused field and clamp it (the host may clear / replace the buffer). */
void SyncEdit(const char* buf) {
	const int n = buf != nullptr ? static_cast<int>(std::strlen(buf)) : 0;
	if (gFocus != gEditFocus) {
		gEditFocus = gFocus;
		gCaret = gAnchor = n;
		gScrollX = 0;
		gDragSelect = false;
		gPendingLen = gPendingNeed = 0;
	}
	if (buf == nullptr) {
		gCaret = gAnchor = 0;
		return;
	}
	gCaret = SnapBoundary(buf, gCaret, n);
	gAnchor = SnapBoundary(buf, gAnchor, n);
}

void DeleteRange(char* buf, int a, int b) {
	const int n = static_cast<int>(std::strlen(buf));
	a = std::clamp(a, 0, n);
	b = std::clamp(b, a, n);
	std::memmove(buf + a, buf + b, static_cast<std::size_t>(n - b + 1));
	gCaret = gAnchor = a;
}

void DeleteSelection(char* buf) {
	if (HasSel()) DeleteRange(buf, SelMin(), SelMax());
}

/** Field filter for one validated sequence (may upper-case). Room id = ASCII alnum; LAN = no blanks; chat = any. */
bool FilterSequence(int kind, unsigned char* seq, int len) {
	if (len != 1) return kind != static_cast<int>(TextKind::RoomId); // room ids are ASCII
	unsigned char& c = seq[0];
	if (c < 32 || c == 127) return false;
	if (kind == static_cast<int>(TextKind::RoomId)) {
		if (c >= 'a' && c <= 'z') c = static_cast<unsigned char>(c - 'a' + 'A');
		return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
	}
	return c != ' ' || kind == static_cast<int>(TextKind::Chat);
}

/** Insert one complete, validated sequence at the caret (replacing the selection). false = rejected / full. */
bool InsertSequence(char* dest, std::size_t cap, int kind, const unsigned char* seq, int len) {
	if (dest == nullptr || cap < 2 || len < 1 || len > 4) return false;
	unsigned char tmp[4];
	std::memcpy(tmp, seq, static_cast<std::size_t>(len));
	if (!FilterSequence(kind, tmp, len)) return false;
	const std::size_t n = std::strlen(dest);
	const std::size_t sel = static_cast<std::size_t>(SelMax() - SelMin());
	if (n - sel + static_cast<std::size_t>(len) >= cap) return false; // never split a codepoint at the cap
	DeleteSelection(dest);
	const std::size_t at = static_cast<std::size_t>(gCaret);
	std::memmove(dest + at + len, dest + at, n - sel - at + 1);
	std::memcpy(dest + at, tmp, static_cast<std::size_t>(len));
	gCaret = gAnchor = gCaret + len;
	return true;
}

void Backspace(char* buf) {
	if (HasSel()) {
		DeleteSelection(buf);
	} else if (gCaret > 0) {
		DeleteRange(buf, Utf8PrevBoundary(buf, gCaret), gCaret);
	}
}

void DeleteForward(char* buf) {
	if (HasSel()) {
		DeleteSelection(buf);
	} else {
		const int n = static_cast<int>(std::strlen(buf));
		if (gCaret < n) DeleteRange(buf, gCaret, Utf8NextBoundary(buf, gCaret, n));
	}
}

/** Clipboard as UTF-8 (DxLib's GetClipboardText reads CF_TEXT in the ANSI code page, which breaks CJK). */
std::string ClipboardGet() {
	std::string out;
#ifdef _WIN32
	if (!OpenClipboard(GetMainWindowHandle())) return out;
	if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
		if (const auto* w = static_cast<const wchar_t*>(GlobalLock(h))) {
			const int bytes = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
			if (bytes > 1) {
				out.resize(static_cast<std::size_t>(bytes));
				WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), bytes, nullptr, nullptr);
				out.resize(static_cast<std::size_t>(bytes - 1));
			}
			GlobalUnlock(h);
		}
	}
	CloseClipboard();
#endif
	return out;
}

void ClipboardSet(const char* s, int len) {
#ifdef _WIN32
	if (s == nullptr || len <= 0) return;
	const int wlen = MultiByteToWideChar(CP_UTF8, 0, s, len, nullptr, 0);
	if (wlen <= 0) return;
	HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (static_cast<SIZE_T>(wlen) + 1) * sizeof(wchar_t));
	if (h == nullptr) return;
	auto* w = static_cast<wchar_t*>(GlobalLock(h));
	if (w == nullptr) {
		GlobalFree(h);
		return;
	}
	MultiByteToWideChar(CP_UTF8, 0, s, len, w, wlen);
	w[wlen] = L'\0';
	GlobalUnlock(h);
	if (!OpenClipboard(GetMainWindowHandle())) {
		GlobalFree(h);
		return;
	}
	EmptyClipboard();
	if (SetClipboardData(CF_UNICODETEXT, h) == nullptr) GlobalFree(h);
	CloseClipboard();
#else
	(void)s;
	(void)len;
#endif
}

/** Paste at the caret: line breaks / tabs become blanks, then each codepoint goes through the field filter. */
void Paste(char* buf, std::size_t cap, int kind) {
	const std::string clip = ClipboardGet();
	if (clip.empty()) return;
	DeleteSelection(buf);
	const auto* p = reinterpret_cast<const unsigned char*>(clip.c_str());
	const auto* end = p + clip.size();
	while (p < end) {
		if (*p == '\r' || *p == '\n' || *p == '\t') {
			if (*p == '\r' && p + 1 < end && p[1] == '\n') ++p;
			const unsigned char blank = ' ';
			(void)InsertSequence(buf, cap, kind, &blank, 1);
			++p;
			continue;
		}
		const int len = LeadLen(*p);
		if (len == 0 || p + len > end || !SeqValid(p, len)) {
			++p;
			continue;
		}
		const std::size_t before = std::strlen(buf);
		if (!InsertSequence(buf, cap, kind, p, len) && before + static_cast<std::size_t>(len) >= cap) break; // full
		p += len;
	}
}

void FeedByte(char* dest, std::size_t cap, int kind, unsigned char b) {
	if (b == CTRL_CODE_BS || b == 127) { // Backspace: one codepoint (or the selection), never one byte
		gPendingLen = gPendingNeed = 0;
		Backspace(dest);
		return;
	}
	if (b < 0x20) {
		gPendingLen = gPendingNeed = 0;
		switch (b) {
		case CTRL_CODE_ALL:
			gAnchor = 0;
			gCaret = static_cast<int>(std::strlen(dest));
			break;
		case CTRL_CODE_COPY:
			if (HasSel()) ClipboardSet(dest + SelMin(), SelMax() - SelMin());
			break;
		case CTRL_CODE_CUT:
			if (HasSel()) {
				ClipboardSet(dest + SelMin(), SelMax() - SelMin());
				DeleteSelection(dest);
			}
			break;
		case CTRL_CODE_PASTE: Paste(dest, cap, kind); break;
		default: break; // CR is handled by PumpTextInput; Tab / Esc / others are ignored
		}
		return;
	}
	if (gPendingNeed > 0) {
		if ((b & 0xC0) == 0x80) {
			gPending[gPendingLen++] = b;
			if (gPendingLen == gPendingNeed) {
				if (SeqValid(gPending, gPendingLen)) (void)InsertSequence(dest, cap, kind, gPending, gPendingLen);
				gPendingLen = gPendingNeed = 0;
			}
			return;
		}
		gPendingLen = gPendingNeed = 0; // truncated sequence: drop, then treat `b` as a fresh byte
	}
	const int need = LeadLen(b);
	if (need == 1) {
		(void)InsertSequence(dest, cap, kind, &b, 1);
	} else if (need > 1) {
		gPending[0] = b;
		gPendingLen = 1;
		gPendingNeed = need;
	}
	// else: stray continuation / invalid lead byte → ignored
}

/** Caret keys (DirectInput, own repeat). Shift extends the selection; without it a selection collapses first. */
void HandleCaretKeys(char* buf) {
	const int now = static_cast<int>(GetNowCount());
	const bool fireLeft = RepeatFire(gRepeat[0], now);
	const bool fireRight = RepeatFire(gRepeat[1], now);
	const bool fireHome = RepeatFire(gRepeat[2], now);
	const bool fireEnd = RepeatFire(gRepeat[3], now);
	const bool fireDel = RepeatFire(gRepeat[4], now);
	if (gImeBusy) return;
	const int n = static_cast<int>(std::strlen(buf));
	const bool shift = ShiftHeld();
	auto moveTo = [&](int pos, int collapseTo) {
		if (shift) {
			gCaret = pos;
		} else {
			gCaret = gAnchor = HasSel() ? collapseTo : pos;
		}
	};
	if (fireLeft) moveTo(Utf8PrevBoundary(buf, gCaret), SelMin());
	if (fireRight) moveTo(Utf8NextBoundary(buf, gCaret, n), SelMax());
	if (fireHome) moveTo(0, 0);
	if (fireEnd) moveTo(n, n);
	if (fireDel) DeleteForward(buf);
}

ImageFont* ImgFor(skstruct* sk, const SRCstruct& src) { return ArenaSkinImageFont(sk, src.cycle); }

int FontStrW(int fh, const char* s, int len, ImageFont* imF) {
	return ArenaMeasureText(s, len, fh, imF);
}

/** Screen x of byte 0 of `text` for one field. Focused: scroll keeps caret (+ composition) visible; else tail. */
int FieldTextX(const DSTdraw& d, const SRCstruct& src, const char* text, bool focused, bool updateScroll, ImageFont* imF) {
	const int pad = src.op2 > 0 ? src.op2 : 0;
	const int innerW = static_cast<int>(d.w) - pad * 2;
	const int x0 = static_cast<int>(d.x) + pad;
	const int len = static_cast<int>(std::strlen(text));
	const int fh = src.fontHandle;
	const int compW = focused ? FontStrW(fh, gIme.text.c_str(), static_cast<int>(gIme.text.size()), imF) : 0;
	const int textW = FontStrW(fh, text, len, imF) + compW;
	if (textW <= innerW) {
		if (focused && updateScroll) gScrollX = 0;
		if (src.align == 1) return x0 + (innerW - textW) / 2;
		if (src.align == 2) return x0 + innerW - textW;
		return x0;
	}
	if (!focused) return x0 + innerW - textW; // keep the tail in view
	const int caretX = FontStrW(fh, text, std::clamp(gCaret, 0, len), imF) + compW;
	int scroll = gScrollX;
	if (caretX - scroll > innerW - 2) scroll = caretX - (innerW - 2);
	if (caretX - compW - scroll < 0) scroll = caretX - compW;
	scroll = std::clamp(scroll, 0, (std::max)(0, textW - innerW + 2));
	if (updateScroll) gScrollX = scroll;
	return x0 - scroll;
}

/** Nearest codepoint boundary to screen x `mx` in a field whose byte 0 is drawn at `textX`. */
int CaretFromX(const SRCstruct& src, const char* text, int textX, int mx, ImageFont* imF) {
	const int n = static_cast<int>(std::strlen(text));
	int best = 0;
	int bestDist = std::abs(mx - textX);
	for (int pos = Utf8NextBoundary(text, 0, n); pos > 0; pos = Utf8NextBoundary(text, pos, n)) {
		const int dist = std::abs(mx - (textX + FontStrW(src.fontHandle, text, pos, imF)));
		if (dist < bestDist) {
			best = pos;
			bestDist = dist;
		}
		if (pos >= n) break;
	}
	return best;
}

// I10 fallback chain: first installed JA face, then the KO face. Each face is tried by English then local name.
struct CjkFace {
	const char* en;
	const char* local; // UTF-8
};
constexpr CjkFace kJaFaces[] = {
	{"Meiryo", "\xE3\x83\xA1\xE3\x82\xA4\xE3\x83\xAA\xE3\x82\xAA"},                                     // メイリオ
	{"Yu Gothic", "\xE6\xB8\xB8\xE3\x82\xB4\xE3\x82\xB7\xE3\x83\x83\xE3\x82\xAF"},                       // 游ゴシック
	{"MS Gothic", "\xEF\xBC\xAD\xEF\xBC\xB3 \xE3\x82\xB4\xE3\x82\xB7\xE3\x83\x83\xE3\x82\xAF"},          // ＭＳ ゴシック
};
constexpr CjkFace kKoFace = {"Malgun Gothic", "\xEB\xA7\x91\xEC\x9D\x80 \xEA\xB3\xA0\xEB\x94\x95"}; // 맑은 고딕
std::vector<int> gFallbackFonts;

const char* InstalledName(const CjkFace& f) {
	if (CheckFontName(f.en) == TRUE) return f.en;
	if (CheckFontName(f.local) == TRUE) return f.local;
	return nullptr;
}

/** Resolve one object's draw state this frame. false = hidden. Coordinates include skin shift + overlay offset. */
bool ResolveIn(SkinObject& so, game* g, skstruct* sk, Timer* T, int i, int offX, int offY, DSTdraw& out) {
	DSTstruct& dst = so.dst[i];
	if (dst.dstCount <= 0 || dst.dataSize <= 0) return false;
	if (!GetOptionFlag_dst(g, dst.opt1) || !GetOptionFlag_dst(g, dst.opt2) || !GetOptionFlag_dst(g, dst.opt3)) {
		return false;
	}
	out = SetDSTdrawByTime(dst, GetTimeLapse(dst.timer, T));
	if (out.time == -1 || out.w <= 0.f || out.h <= 0.f || out.a <= 0) return false;
	int lox = 0;
	int loy = 0;
	LayerOffsetFromDst(dst, lox, loy);
	out.x += static_cast<float>(sk->adjust.shift_x + offX + lox);
	out.y += static_cast<float>(sk->adjust.shift_y + offY + loy);
	return true;
}

bool Resolve(game* g, skstruct* sk, Timer* T, int i, int offX, int offY, DSTdraw& out) {
	return ResolveIn(Objects(sk), g, sk, T, i, offX, offY, out);
}

bool PointIn(const DSTdraw& d, int mx, int my) {
	return mx >= static_cast<int>(d.x) && my >= static_cast<int>(d.y) && mx < static_cast<int>(d.x + d.w)
		&& my < static_cast<int>(d.y + d.h);
}

// PLAYERLIST runtime (shared by every PLAYERLIST object; selection is read by the overlay for BUTTON 422/423).
constexpr int kMinListW = 48;
constexpr int kMaxListW = 1280;
constexpr int kHandleHalf = 4; // px each side of the right edge that grabs the resize handle
int gSelIndex = -1;
int gSelPlayerId = 0;
int gListScroll = 0;
int gListW = 0; // persisted override (arena.ini playerListW); 0 = DST width
bool gListWLoaded = false;
bool gResizeActive = false;
int gResizeStartX = 0;
int gResizeStartW = 0;

// CHATLOG runtime (shared by every CHATLOG object).
int gChatScroll = 0;    // first visible wrapped line (valid while !gChatStick)
bool gChatStick = true; // pinned to the newest line
// Wrap cache: re-wrapped only when the log content, wrap width or font changes.
std::vector<std::string> gChatLines;
std::size_t gChatSig = 0;
int gChatSigW = -1;
int gChatSigFont = -2;
int gChatSigCycle = -2;
bool gChatSigValid = false;

void EnsureListWidthLoaded() {
	if (gListWLoaded) return;
	gListWLoaded = true;
	const int w = openlr2::arena_gui::LoadPlayerListWidth();
	gListW = w > 0 ? ClampListWidth(w) : 0;
}

int EffectiveListW(const DSTdraw& d) {
	EnsureListWidthLoaded();
	return gListW > 0 ? gListW : static_cast<int>(d.w);
}

int ListRowH(skstruct* sk, const SRCstruct& src) {
	if (src.op1 > 0) return src.op1;
	return ArenaFontPixelH(src.fontHandle, ImgFor(sk, src)) + 4;
}

int ListVisibleRows(const DSTdraw& d, int rowH) {
	const int v = rowH > 0 ? static_cast<int>(d.h) / rowH : 0;
	return v < 1 ? 1 : v;
}

} // namespace

// Panel drag origins (sample skin absolute homes). Zero = authored coordinates.
int gOxMenu = 0;
int gOyMenu = 0;
int gOxGraph = 0;
int gOyGraph = 0;
int gOxHud = 0;
int gOyHud = 0;

void SetLayerOrigins(int menuX, int menuY, int graphX, int graphY, int hudX, int hudY) {
	gOxMenu = menuX - 40;
	gOyMenu = menuY - 40;
	gOxGraph = graphX - 580;
	gOyGraph = graphY - 40;
	gOxHud = hudX - 580;
	gOyHud = hudY - 460;
}

void LayerOffsetFromDst(const DSTstruct& dst, int& ox, int& oy) {
	const int opts[3] = {dst.opt1, dst.opt2, dst.opt3};
	for (int o : opts) {
		const int a = o < 0 ? -o : o;
		if (a == 1001) {
			ox = gOxGraph;
			oy = gOyGraph;
			return;
		}
		if (a == 1002) {
			ox = gOxHud;
			oy = gOyHud;
			return;
		}
	}
	ox = gOxMenu;
	oy = gOyMenu;
}

FocusField& FocusRef() { return gFocus; }

void Utf8PopBack(char* s) {
	if (s == nullptr) return;
	std::size_t n = std::strlen(s);
	if (n == 0) return;
	std::size_t i = n - 1;
	int back = 0;
	while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80 && back < 3) {
		--i;
		++back;
	}
	// Corrupt tail (continuation bytes after an ASCII byte): drop only the stray bytes, keep the ASCII char.
	if (back > 0 && LeadLen(static_cast<unsigned char>(s[i])) <= 1) ++i;
	s[i] = '\0';
}

int Utf8PrevBoundary(const char* s, int pos) {
	if (s == nullptr || pos <= 0) return 0;
	--pos;
	while (pos > 0 && IsCont(s[pos])) --pos;
	return pos;
}

int Utf8NextBoundary(const char* s, int pos, int n) {
	if (s == nullptr || pos >= n) return n < 0 ? 0 : n;
	++pos;
	while (pos < n && IsCont(s[pos])) ++pos;
	return pos;
}

bool Utf8Valid(const char* s) {
	if (s == nullptr) return true;
	const unsigned char* p = reinterpret_cast<const unsigned char*>(s);
	while (*p != 0) {
		const int len = LeadLen(*p);
		if (len == 0) return false;
		for (int k = 1; k < len; ++k) {
			if (p[k] == 0) return false;
		}
		if (!SeqValid(p, len)) return false;
		p += len;
	}
	return true;
}

void ResetRuntime() {
	gFocus = FocusField::None;
	gPendingLen = gPendingNeed = 0;
	gEditFocus = FocusField::None;
	gCaret = gAnchor = gScrollX = 0;
	gDragSelect = false;
	UpdateIme(false);
	gSelIndex = -1;
	gSelPlayerId = 0;
	gListScroll = 0;
	gResizeActive = false;
	gChatScroll = 0;
	gChatStick = true;
	gChatSigValid = false; // font handles change on skin reload
}

// --- PLAYERLIST -----------------------------------------------------------------------------------

int ClampScroll(int scroll, int rowCount, int visibleRows) {
	const int maxFirst = rowCount - visibleRows;
	if (maxFirst <= 0) return 0;
	return scroll < 0 ? 0 : (scroll > maxFirst ? maxFirst : scroll);
}

int ClampListWidth(int w) {
	return w < kMinListW ? kMinListW : (w > kMaxListW ? kMaxListW : w);
}

std::string PeerRowLabel(const ArenaPeer& p, const ArenaRoomState& state, bool hostIcon) {
	const bool readyOk = p.ready && !state.chartHash.empty() && p.selectedHash == state.chartHash;
	const bool host = p.isHost || p.playerId == state.hostId;
	std::string s;
	if (host && !hostIcon) s += "* ";
	if (readyOk) s += "[R] ";
	s += p.username;
	return s;
}

int SelectedPeerIndex() { return gSelIndex; }

void SelectPeer(const ArenaRoomState& state, int index) {
	if (index < 0 || index >= static_cast<int>(state.players.size())) {
		gSelIndex = -1;
		gSelPlayerId = 0;
		return;
	}
	gSelIndex = index;
	gSelPlayerId = state.players[static_cast<size_t>(index)].playerId;
}

void SyncSelection(const ArenaRoomState& state) {
	if (gSelIndex < 0) return;
	if (state.connected) {
		for (std::size_t i = 0; i < state.players.size(); ++i) {
			if (state.players[i].playerId == gSelPlayerId) {
				gSelIndex = static_cast<int>(i);
				return;
			}
		}
	}
	gSelIndex = -1;
	gSelPlayerId = 0;
}

bool ParseSrcPlayerList(skstruct* sk, const CSVbuf& csv, int line) {
	(void)line;
	SkinObject& so = sk->arenaPlayerList;
	SRCstruct& src = so.src[so.srcSize];
	src.n = csv.val[1];
	src.cycle = csv.val[2];
	src.fontHandle = sk->fontHandle[csv.val[2]]; // same as #SRC_TEXT / BAR_TITLE
	src.op1 = csv.val[3] < 0 ? 0 : csv.val[3]; // row height px (0 = font height + 4)
	src.align = csv.val[4];
	src.op2 = csv.val[5] < 0 ? 0 : csv.val[5]; // inner padding (px)
	src.op3 = csv.val[6];                      // 0 = default box, 1 = no box
	// Optional host badge: <gr>,<sx>,<sy>,<sw>,<sh> → DerivationGraph in grHandles[0]; sx/sy store draw size.
	src.sx = 0;
	src.sy = 0;
	if (csv.val[10] > 0 && csv.val[11] > 0) {
		const int gr = csv.val[7];
		const int sx = csv.val[8] < 0 ? 0 : csv.val[8];
		const int sy = csv.val[9] < 0 ? 0 : csv.val[9];
		const int sw = csv.val[10];
		const int sh = csv.val[11];
		if (gr >= 0 && gr < 200 && sk->GrHandle[gr] != 0 && sk->GrHandle[gr] != -1) {
			if (src.count < 1) {
				src.count = 1;
				src.grHandles = static_cast<int*>(std::realloc(src.grHandles, sizeof(int)));
			}
			if (src.grHandles != nullptr) {
				if (src.graphcount > 0 && src.grHandles[0] != -1 && src.grHandles[0] != 0) {
					DeleteGraph(src.grHandles[0]);
				}
				src.grHandles[0] = DerivationGraph(sx, sy, sw, sh, sk->GrHandle[gr]);
				src.graphcount = 1;
				src.sx = sw;
				src.sy = sh;
			}
		}
	}
	so.srcSize++;
	return true;
}

void UpdatePlayerLists(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state) {
	SyncSelection(state);
	SkinObject& so = sk->arenaPlayerList;
	const int rows = state.connected ? static_cast<int>(state.players.size()) : 0;

	if (gResizeActive) {
		// Drag continues even if the cursor leaves the strip; released / lost press ends it.
		if (in.mouseL == 1 || in.mouseL == 2) {
			gListW = ClampListWidth(gResizeStartW + (in.mx - gResizeStartX));
			return;
		}
		gResizeActive = false;
		openlr2::arena_gui::SavePlayerListWidth(gListW);
		return;
	}

	for (int i = 0; i < so.srcSize; ++i) {
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		const int rowH = ListRowH(sk, so.src[i]);
		const int visible = ListVisibleRows(d, rowH);
		gListScroll = ClampScroll(gListScroll, rows, visible);
		if (!in.allowed) continue;
		const int w = EffectiveListW(d);
		const int x = static_cast<int>(d.x);
		const int y = static_cast<int>(d.y);
		const int h = static_cast<int>(d.h);
		const bool inY = in.my >= y && in.my < y + h;
		if (in.mouseL == 1 && inY && in.mx >= x + w - kHandleHalf && in.mx <= x + w + kHandleHalf) {
			gResizeActive = true;
			gResizeStartX = in.mx;
			gResizeStartW = w;
			gListW = w;
			return;
		}
		if (!(inY && in.mx >= x && in.mx < x + w)) continue;
		if (in.wheel != 0) gListScroll = ClampScroll(gListScroll - in.wheel, rows, visible);
		if (in.mouseL == 1) {
			const int row = (in.my - y) / rowH;
			const int idx = gListScroll + row;
			if (row < visible && idx >= 0 && idx < rows) SelectPeer(state, idx);
		}
		return; // one list handles the pointer
	}
}

void DrawPlayerLists(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state) {
	SkinObject& so = sk->arenaPlayerList;
	if (so.srcSize <= 0) return;
	std::vector<std::string> labels;
	std::vector<char> hosts;
	bool anyHostIcon = false;
	for (int i = 0; i < so.srcSize; ++i) {
		const SRCstruct& src = so.src[i];
		if (src.graphcount > 0 && src.grHandles != nullptr && src.grHandles[0] > 0) {
			anyHostIcon = true;
			break;
		}
	}
	if (state.connected) {
		labels.reserve(state.players.size());
		hosts.reserve(state.players.size());
		for (const auto& p : state.players) {
			const bool host = p.isHost || p.playerId == state.hostId;
			hosts.push_back(host ? 1 : 0);
			labels.push_back(PeerRowLabel(p, state, anyHostIcon));
		}
	}
	for (int i = 0; i < so.srcSize; ++i) {
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		const SRCstruct& src = so.src[i];
		const int rowH = ListRowH(sk, src);
		ImageFont* imF = ImgFor(sk, src);
		const int visible = ListVisibleRows(d, rowH);
		const int w = EffectiveListW(d);
		const int x = static_cast<int>(d.x);
		const int y = static_cast<int>(d.y);
		const int h = static_cast<int>(d.h);
		const bool inY = in.my >= y && in.my < y + h;
		ArenaPlayerListView view;
		view.rows = &labels;
		view.isHost = hosts.empty() ? nullptr : &hosts;
		view.firstRow = ClampScroll(gListScroll, static_cast<int>(labels.size()), visible);
		view.rowH = rowH;
		view.width = w;
		view.selected = gSelIndex;
		if (src.graphcount > 0 && src.grHandles != nullptr && src.grHandles[0] > 0) {
			view.hostIcon = src.grHandles[0];
			view.hostIconW = src.sx > 0 ? src.sx : 18;
			view.hostIconH = src.sy > 0 ? src.sy : 18;
		}
		if (in.allowed && inY && in.mx >= x && in.mx < x + w) {
			const int row = (in.my - y) / rowH;
			if (row < visible && view.firstRow + row < static_cast<int>(labels.size())) view.hover = view.firstRow + row;
		}
		view.handleHot = gResizeActive
			|| (in.allowed && inY && in.mx >= x + w - kHandleHalf && in.mx <= x + w + kHandleHalf);
		view.imgFont = imF;
		LRDrawArenaPlayerList(d, src, view);
	}
}

bool ResolveHostActionTarget(const ArenaRoomState& state, int& peerId) {
	if (!state.connected || state.selfPlayerId == 0 || state.selfPlayerId != state.hostId) return false;
	const int idx = gSelIndex;
	if (idx < 0 || idx >= static_cast<int>(state.players.size())) return false;
	const ArenaPeer& p = state.players[static_cast<size_t>(idx)];
	if (p.playerId == state.selfPlayerId) return false;
	peerId = p.playerId;
	return true;
}

// --- CHATLOG --------------------------------------------------------------------------------------

namespace {

constexpr int kChatBarW = 6; // px reserved on the right for the scrollbar (always, so wrapping never reflows)

int ChatLineH(skstruct* sk, const SRCstruct& src) {
	if (src.op1 > 0) return src.op1;
	return ArenaFontPixelH(src.fontHandle, ImgFor(sk, src)) + 2;
}

int ChatWrapW(const DSTdraw& d, const SRCstruct& src) {
	const int pad = src.op2 > 0 ? src.op2 : 0;
	const int w = static_cast<int>(d.w) - pad * 2 - kChatBarW;
	return w < 1 ? 1 : w;
}

std::size_t HashLog(const std::vector<std::string>& log) {
	std::size_t h = 1469598103934665603ull;
	for (const auto& s : log) {
		for (const unsigned char c : s) h = (h ^ c) * 1099511628211ull;
		h = (h ^ 0xFFu) * 1099511628211ull; // entry separator
	}
	return h ^ log.size();
}

/** Wrapped visual lines of the chat log for this object (cached). Width: ImageFont or DxLib metrics. */
const std::vector<std::string>& WrappedChat(const std::vector<std::string>& log, int wrapW, skstruct* sk, const SRCstruct& src) {
	const std::size_t sig = HashLog(log);
	if (gChatSigValid && sig == gChatSig && wrapW == gChatSigW && src.fontHandle == gChatSigFont && src.cycle == gChatSigCycle) {
		return gChatLines;
	}
	gChatLines.clear();
	const int fh = src.fontHandle;
	ImageFont* imF = ImgFor(sk, src);
	const CodepointWidthFn width = [fh, imF](const char* cp, int len) { return FontStrW(fh, cp, len, imF); };
	std::vector<WrapSpan> spans;
	for (const auto& entry : log) {
		spans.clear();
		WrapUtf8(entry.c_str(), wrapW, width, spans);
		for (const auto& sp : spans) gChatLines.emplace_back(entry, static_cast<std::size_t>(sp.off), static_cast<std::size_t>(sp.len));
	}
	gChatSig = sig;
	gChatSigW = wrapW;
	gChatSigFont = src.fontHandle;
	gChatSigCycle = src.cycle;
	gChatSigValid = true;
	return gChatLines;
}

const std::vector<std::string>& EmptyLog() {
	static const std::vector<std::string> kEmpty;
	return kEmpty;
}

} // namespace

bool ParseSrcChatLog(skstruct* sk, const CSVbuf& csv, int line) {
	(void)line;
	SkinObject& so = sk->arenaChatLog;
	SRCstruct& src = so.src[so.srcSize];
	src.n = csv.val[1];
	src.cycle = csv.val[2];
	src.fontHandle = sk->fontHandle[csv.val[2]]; // same as #SRC_TEXT / BAR_TITLE
	src.op1 = csv.val[3] < 0 ? 0 : csv.val[3]; // line height px (0 = font height + 2)
	src.op2 = csv.val[4] < 0 ? 0 : csv.val[4]; // inner padding (px)
	src.op3 = csv.val[5];                      // 0 = default box, 1 = no box
	so.srcSize++;
	return true;
}

void ChatStickToBottom() { gChatStick = true; }

void UpdateChatLogs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state) {
	SkinObject& so = sk->arenaChatLog;
	const std::vector<std::string>& log = state.connected ? state.chatLog : EmptyLog();
	for (int i = 0; i < so.srcSize; ++i) {
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		const int lineH = ChatLineH(sk, so.src[i]);
		const int visible = lineH > 0 ? (static_cast<int>(d.h) / lineH < 1 ? 1 : static_cast<int>(d.h) / lineH) : 1;
		const int total = static_cast<int>(WrappedChat(log, ChatWrapW(d, so.src[i]), sk, so.src[i]).size());
		const int maxFirst = total > visible ? total - visible : 0;
		if (gChatStick) gChatScroll = maxFirst;
		gChatScroll = ClampScroll(gChatScroll, total, visible);
		const bool inside = in.allowed && in.mx >= static_cast<int>(d.x) && in.my >= static_cast<int>(d.y)
			&& in.mx < static_cast<int>(d.x + d.w) && in.my < static_cast<int>(d.y + d.h);
		if (inside && in.wheel != 0) gChatScroll = ClampScroll(gChatScroll - in.wheel, total, visible);
		gChatStick = gChatScroll >= maxFirst; // reaching the end re-sticks; scrolling up unsticks
		return; // one log owns the scroll state
	}
}

void DrawChatLogs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state) {
	(void)in;
	SkinObject& so = sk->arenaChatLog;
	const std::vector<std::string>& log = state.connected ? state.chatLog : EmptyLog();
	for (int i = 0; i < so.srcSize; ++i) {
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		const int lineH = ChatLineH(sk, so.src[i]);
		const int visible = lineH > 0 ? (static_cast<int>(d.h) / lineH < 1 ? 1 : static_cast<int>(d.h) / lineH) : 1;
		const auto& wrapped = WrappedChat(log, ChatWrapW(d, so.src[i]), sk, so.src[i]);
		const int total = static_cast<int>(wrapped.size());
		const int maxFirst = total > visible ? total - visible : 0;
		const int first = gChatStick ? maxFirst : ClampScroll(gChatScroll, total, visible);
		std::vector<std::string> slice;
		for (int k = 0; k < visible && first + k < total; ++k) slice.push_back(wrapped[static_cast<size_t>(first + k)]);
		ArenaChatLogView view;
		view.lines = &slice;
		view.totalLines = total;
		view.firstLine = first;
		view.lineH = lineH;
		view.imgFont = ImgFor(sk, so.src[i]);
		LRDrawArenaChatLog(d, so.src[i], view);
	}
}

// --- GRAPH ----------------------------------------------------------------------------------------

namespace {

int gGraphTab = 0;
int gGraphScroll = 0; // first visible Details row (shared by every Details object)

int GraphFontH(skstruct* sk, const SRCstruct& src) {
	return ArenaFontPixelH(src.fontHandle, ImgFor(sk, src));
}

int GraphRowH(skstruct* sk, const SRCstruct& src) { return src.op1 > 0 ? src.op1 : GraphFontH(sk, src) + 4; }

/** Details rows that fit under the header row (at least one). */
int GraphVisibleRows(const DSTdraw& d, int rowH) {
	const int v = rowH > 0 ? (static_cast<int>(d.h) - rowH) / rowH : 0;
	return v < 1 ? 1 : v;
}

bool GraphHasPeers(const ArenaRoomState& state) { return state.connected && !state.players.empty(); }

/** Peers ordered for the active tab (descending, ties by playerId) - same order as the skin graph. */
std::vector<ArenaPeer> SortedPeers(const ArenaRoomState& state, int tab) {
	std::vector<ArenaPeer> peers = state.players;
	const auto key = [tab](const ArenaPeer& p) {
		if (tab == 0) return openlr2::arena_gui::ExScore(p.score);
		if (tab == 1) return openlr2::arena_gui::BpScore(p.score);
		return p.score.maxCombo;
	};
	std::sort(peers.begin(), peers.end(), [&](const ArenaPeer& a, const ArenaPeer& b) {
		const int va = key(a);
		const int vb = key(b);
		if (va != vb) return va > vb;
		return a.playerId < b.playerId;
	});
	return peers;
}

} // namespace

int& GraphTabRef() { return gGraphTab; }

int GraphWidth(int minW, int colW, int nPlayers, int dstW, int maxW) {
	const int n = nPlayers < 0 ? 0 : nPlayers;
	// No peers yet: keep the DST width so the empty-state message is not a 100px-tall strip.
	long long w = (colW > 0 && n > 0)
		? static_cast<long long>(minW > 0 ? minW : 0) + static_cast<long long>(n) * colW
		: dstW;
	if (w > maxW) w = maxW;
	return w < 1 ? 1 : static_cast<int>(w);
}

bool ParseSrcGraph(skstruct* sk, const CSVbuf& csv, int line) {
	(void)line;
	SkinObject& so = sk->arenaGraph;
	SRCstruct& src = so.src[so.srcSize];
	src.n = csv.val[1];
	src.cycle = csv.val[2];
	src.fontHandle = sk->fontHandle[csv.val[2]]; // same as #SRC_TEXT / BAR_TITLE
	const int part = csv.val[3];
	src.st = (part >= 0 && part <= static_cast<int>(GraphPart::Footer)) ? part : 0;
	src.op1 = csv.val[4] < 0 ? 0 : csv.val[4]; // Details row height px (0 = font height + 4)
	src.op2 = csv.val[5] < 0 ? 0 : csv.val[5]; // inner padding (px)
	src.op4 = csv.val[6] < 0 ? 0 : csv.val[6]; // Bars: per-player column width (0 = fixed DST width)
	src.op5 = csv.val[7] < 0 ? 0 : csv.val[7]; // Bars: base width
	src.op3 = csv.val[8];                      // 0 = default box, 1 = no box
	so.srcSize++;
	return true;
}

ButtonHit PollArenaButtons(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in) {
	ButtonHit hit;
	if (!in.allowed || in.mouseL != 1 || gResizeActive) return hit;
	// Item-edit modal: ignore every other Arena BUTTON (Settings SFX Play/Browse sit on the same
	// coords as Spiral/Sidejump/Threshold +/- and would steal the click → SFX + hitch).
	const bool itemEditOnly = openlr2::arena_overlay::IsModalOpen() && !openlr2::arena_overlay::IsWaitingForKeyBind();
	SkinObject& so = sk->otherObject[1];
	for (int i = so.srcSize - 1; i >= 0; --i) {
		const int op = so.src[i].op1;
		if (!IsArenaButtonOp(op)) continue;
		if (itemEditOnly) {
			const bool ok = (op >= 425 && op <= 427) || (op >= 450 && op <= 453) || op == 440;
			if (!ok) continue;
		}
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		// Item +/- / threshold buttons are small: inflate hit box so clicks are not missed.
		if (op >= 450 && op <= 453) {
			d.x -= 3.f;
			d.y -= 3.f;
			d.w += 6.f;
			d.h += 6.f;
		}
		if (!PointIn(d, in.mx, in.my)) continue;
		hit.op = op;
		hit.arg = so.src[i].op4 < 0 ? 0 : so.src[i].op4;
		return hit;
	}
	return hit;
}

bool ButtonsBounds(game* g, skstruct* sk, Timer* T, int offX, int offY, int opMin, int opMax, int& x0, int& y0, int& x1, int& y1) {
	SkinObject& so = sk->otherObject[1];
	bool any = false;
	for (int i = 0; i < so.srcSize; ++i) {
		const int op = so.src[i].op1;
		if (op < opMin || op > opMax) continue;
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		const int ax = static_cast<int>(d.x);
		const int ay = static_cast<int>(d.y);
		const int bx = static_cast<int>(d.x + d.w);
		const int by = static_cast<int>(d.y + d.h);
		if (!any) {
			x0 = ax;
			y0 = ay;
			x1 = bx;
			y1 = by;
			any = true;
		} else {
			x0 = std::min(x0, ax);
			y0 = std::min(y0, ay);
			x1 = std::max(x1, bx);
			y1 = std::max(y1, by);
		}
	}
	return any;
}

int MaxButtonArg(const skstruct* sk, int opMin, int opMax) {
	const SkinObject& so = sk->otherObject[1];
	int best = -1;
	for (int i = 0; i < so.srcSize; ++i) {
		const int op = so.src[i].op1;
		if (op < opMin || op > opMax) continue;
		best = std::max(best, so.src[i].op4 < 0 ? 0 : so.src[i].op4);
	}
	return best;
}

std::vector<std::string> WrapForTextSlot(const skstruct* sk, int slot, const std::string& s, int maxLines) {
	std::vector<std::string> out;
	if (maxLines < 1) return out;
	const SkinObject& so = sk->otherObject[0];
	int fh = -1;
	int cycle = 0;
	int w = 0;
	for (int i = 0; i < so.srcSize; ++i) {
		if (so.src[i].st != slot) continue;
		const DSTstruct& dst = so.dst[i];
		if (dst.dataSize <= 0 || dst.draw == nullptr) continue;
		fh = so.src[i].fontHandle;
		cycle = so.src[i].cycle;
		w = static_cast<int>(dst.draw[0].w) - 4;
		break;
	}
	if (w <= 0) {
		out.push_back(s);
		return out;
	}
	ImageFont* imF = ArenaSkinImageFont(const_cast<skstruct*>(sk), cycle);
	const CodepointWidthFn width = [fh, imF](const char* cp, int len) { return ArenaMeasureText(cp, len, fh, imF); };
	std::vector<WrapSpan> spans;
	WrapUtf8(s.c_str(), w, width, spans);
	for (const auto& sp : spans) {
		if (static_cast<int>(out.size()) >= maxLines) break;
		out.emplace_back(s, static_cast<std::size_t>(sp.off), static_cast<std::size_t>(sp.len));
	}
	return out;
}

void UpdateGraphs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state) {
	SkinObject& so = sk->arenaGraph;
	const int rows = GraphHasPeers(state) ? static_cast<int>(state.players.size()) : 0;
	for (int i = 0; i < so.srcSize; ++i) {
		if (so.src[i].st != static_cast<int>(GraphPart::Details)) continue;
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		const int visible = GraphVisibleRows(d, GraphRowH(sk, so.src[i]));
		gGraphScroll = ClampScroll(gGraphScroll, rows, visible);
		const bool inside = in.allowed && PointIn(d, in.mx, in.my);
		if (inside && in.wheel != 0) gGraphScroll = ClampScroll(gGraphScroll - in.wheel, rows, visible);
		return; // one table owns the scroll state
	}
}

void DrawGraphs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state) {
	(void)in;
	SkinObject& so = sk->arenaGraph;
	if (so.srcSize <= 0) return;
	const bool hasPeers = GraphHasPeers(state);
	const int tab = gGraphTab < 0 ? 0 : (gGraphTab > 2 ? 2 : gGraphTab);

	// Per-frame data shared by every GRAPH object.
	std::vector<ArenaPeer> peers;
	std::vector<ArenaGraphBar> bars;
	std::vector<ArenaGraphRow> rows;
	int axisMax = 1;
	int maxScore = 0;
	unsigned footerOption = 0;
	unsigned footerGauge = 0;
	bool footerValid = false;
	if (hasPeers) {
		peers = SortedPeers(state, tab);
		maxScore = openlr2::arena::CachedChartMaxEx();
		if (maxScore <= 0) maxScore = std::max(0, openlr2::arena_gui::ChartMaxEx(g, state));
		if (tab == 0) axisMax = std::max(1, maxScore);
		else if (tab == 2) axisMax = maxScore > 0 ? maxScore / 2 : 1;
		for (const auto& p : peers) {
			ArenaGraphBar bar;
			bar.name = p.username;
			if (tab == 0) bar.value = openlr2::arena_gui::ExScore(p.score);
			else if (tab == 1) bar.value = openlr2::arena_gui::BpScore(p.score);
			else bar.value = p.score.maxCombo;
			if (tab != 0) axisMax = std::max(axisMax, bar.value);
			bars.push_back(std::move(bar));
			ArenaGraphRow row;
			row.name = p.username;
			row.ex = openlr2::arena_gui::ExScore(p.score);
			row.ratePercent = openlr2::arena_gui::ExRatePercent(p.score);
			row.bp = openlr2::arena_gui::BpScore(p.score);
			row.pgreat = p.score.pgreat;
			row.great = p.score.great;
			row.good = p.score.good;
			row.bad = p.score.bad;
			row.poor = p.score.poor;
			rows.push_back(std::move(row));
		}
		unsigned opt = 0;
		unsigned gauge = 0;
		for (const auto& p : peers) {
			if (p.playerId == state.selfPlayerId || p.isHost) {
				opt = p.option;
				gauge = p.gauge;
				if (p.playerId == state.selfPlayerId) break;
			}
		}
		footerOption = opt;
		footerGauge = gauge;
		footerValid = true;
	}

	const ArenaGraphChrome* chrome = ArenaEnsureGraphChrome(sk);
	for (int i = 0; i < so.srcSize; ++i) {
		DSTdraw d;
		if (!ResolveIn(so, g, sk, T, i, offX, offY, d)) continue;
		const SRCstruct& src = so.src[i];
		ArenaGraphView view;
		view.part = src.st;
		view.tab = tab;
		view.chrome = chrome;
		if (src.st == static_cast<int>(GraphPart::Bars)) {
			view.width = GraphWidth(src.op5, src.op4, static_cast<int>(bars.size()), static_cast<int>(d.w), skinSizeX - static_cast<int>(d.x));
			view.bars = &bars;
			view.axisMax = axisMax;
			view.maxEx = tab == 0 ? maxScore : 0;
		} else if (src.st == static_cast<int>(GraphPart::Details)) {
			if (!hasPeers) continue;
			const int rowH = GraphRowH(sk, src);
			const int visible = GraphVisibleRows(d, rowH);
			view.rows = &rows;
			view.rowH = rowH;
			view.firstRow = ClampScroll(gGraphScroll, static_cast<int>(rows.size()), visible);
		} else {
			if (!hasPeers) continue;
			view.footerOption = footerOption;
			view.footerGauge = footerGauge;
			view.footerValid = footerValid;
		}
		view.imgFont = ImgFor(sk, src);
		LRDrawArenaGraph(d, src, view);
	}
}

void WrapUtf8(const char* s, int maxW, const CodepointWidthFn& width, std::vector<WrapSpan>& out) {
	if (s == nullptr || s[0] == '\0') {
		out.push_back(WrapSpan{0, 0});
		return;
	}
	if (maxW < 1) maxW = 1;
	const int n = static_cast<int>(std::strlen(s));
	int i = 0;
	while (i < n) {
		const int lineStart = i;
		int j = i;
		int w = 0;
		int lastSpace = -1;
		bool overflow = false;
		while (j < n) {
			int len = LeadLen(static_cast<unsigned char>(s[j]));
			if (len < 1) len = 1; // stray continuation byte: advance one byte
			if (j + len > n) len = n - j;
			const int cw = width(s + j, len);
			if (w + cw > maxW && j > lineStart) {
				overflow = true;
				break;
			}
			if (s[j] == ' ') lastSpace = j;
			w += cw;
			j += len;
		}
		if (!overflow) {
			out.push_back(WrapSpan{lineStart, n - lineStart});
			break;
		}
		if (s[j] != ' ' && lastSpace > lineStart) {
			out.push_back(WrapSpan{lineStart, lastSpace - lineStart});
			i = lastSpace + 1;
		} else {
			out.push_back(WrapSpan{lineStart, j - lineStart});
			i = j;
			while (i < n && s[i] == ' ') ++i; // the blank at a break is dropped
		}
	}
}

bool ParseSrcTextInput(skstruct* sk, const CSVbuf& csv, int line) {
	SkinObject& so = Objects(sk);
	const int kind = csv.val[3];
	if (kind < 0 || kind >= kTextKindCount) {
		ErrorLogFmtAdd(
			"スキン読み込みエラー %d行目\n#SRC_ARENA_TEXTINPUT: kind は 0-%d です (%d)\n", line, kTextKindCount - 1, kind
		);
		return false;
	}
	SRCstruct& src = so.src[so.srcSize];
	src.n = csv.val[1];
	src.cycle = csv.val[2];
	src.fontHandle = sk->fontHandle[csv.val[2]]; // same as #SRC_TEXT / BAR_TITLE
	src.op1 = kind;
	src.align = csv.val[4];
	src.op2 = csv.val[5] < 0 ? 0 : csv.val[5]; // inner padding (px)
	src.op3 = csv.val[6];                      // 0 = default box, 1 = no box (skin draws the backdrop)
	so.srcSize++;
	return true;
}

bool SkinOwnsKind(const skstruct* sk, int kind) {
	const SkinObject& so = Objects(sk);
	for (int i = 0; i < so.srcSize; ++i) {
		if (so.src[i].op1 == kind && so.dst[i].dstCount > 0 && so.dst[i].dataSize > 0) return true;
	}
	return false;
}

namespace {

/** Pointer sample for caret placement: resolved by DrawTextInputs, which has the buffers and the layout. */
struct CaretPointer {
	bool press = false; // press edge on object `obj`
	bool drag = false;  // held after a press on `gDragObj`
	int obj = -1;
	int mx = 0;
	bool shift = false;
};
CaretPointer gCaretPtr;
int gDragObj = -1;

} // namespace

void HandleClicks(game* g, skstruct* sk, Timer* T, int offX, int offY, int mx, int my, int mouseL, bool inputAllowed) {
	gCaretPtr = CaretPointer{};
	if (!inputAllowed || mouseL == 0 || mouseL == 3) gDragSelect = false;
	if (!inputAllowed) return;
	if (mouseL == 2 && gDragSelect) {
		gCaretPtr.drag = true;
		gCaretPtr.mx = mx;
		return;
	}
	if (mouseL != 1) return;
	SkinObject& so = Objects(sk);
	for (int i = 0; i < so.srcSize; ++i) {
		DSTdraw d;
		if (!Resolve(g, sk, T, i, offX, offY, d)) continue;
		if (PointIn(d, mx, my)) {
			gFocus = FocusFromKind(so.src[i].op1);
			gPendingLen = gPendingNeed = 0;
			gCaretPtr.press = true;
			gCaretPtr.obj = i;
			gCaretPtr.mx = mx;
			gCaretPtr.shift = ShiftHeld();
			gDragSelect = true;
			return;
		}
	}
	const int focusedKind = KindFromFocus(gFocus);
	if (focusedKind >= 0 && SkinOwnsKind(sk, focusedKind)) {
		gFocus = FocusField::None;
		gPendingLen = gPendingNeed = 0;
	}
}

TextInputFrameResult PumpTextInput(game* g, skstruct* sk, const TextBuffers& bufs) {
	TextInputFrameResult res;
	const int kind = KindFromFocus(gFocus);
	char* buf = nullptr;
	std::size_t cap = 0;
	const bool haveBuf = KindBuffer(bufs, kind, buf, cap);
	SyncEdit(haveBuf ? buf : nullptr);
	bool enter = false;
	for (;;) {
		const unsigned char ch = static_cast<unsigned char>(GetInputChar(TRUE));
		if (ch == 0) break;
		if (!haveBuf) continue;
		if (ch == CTRL_CODE_CR) {
			enter = true;
			continue;
		}
		FeedByte(buf, cap, kind, ch);
	}
	if (!haveBuf) {
		gPendingLen = gPendingNeed = 0;
		return res;
	}
	if (g != nullptr) HandleCaretKeys(buf);
	if (enter && SkinOwnsKind(sk, kind)) res.committedKind = kind;
	return res;
}

void DrawTextInputs(game* g, skstruct* sk, Timer* T, int offX, int offY, const TextBuffers& bufs) {
	SkinObject& so = Objects(sk);
	const bool caretOn = (GetNowCount() / 500) % 2 == 0;
	{
		char* fbuf = nullptr;
		std::size_t fcap = 0;
		const bool focusChanged = gFocus != gEditFocus;
		SyncEdit(KindBuffer(bufs, KindFromFocus(gFocus), fbuf, fcap) ? fbuf : nullptr);
		if (focusChanged) gCaretPtr.shift = false; // Shift+click on a newly focused field is a plain click
	}
	for (int i = 0; i < so.srcSize; ++i) {
		DSTdraw d;
		if (!Resolve(g, sk, T, i, offX, offY, d)) continue;
		const SRCstruct& src = so.src[i];
		char* buf = nullptr;
		std::size_t cap = 0;
		const char* text = "";
		if (KindBuffer(bufs, src.op1, buf, cap)) text = buf;
		const bool focused = gFocus == FocusFromKind(src.op1);
		ImageFont* imF = ImgFor(sk, src);
		if (focused && buf != nullptr && !gImeBusy) {
			if (gCaretPtr.press && gCaretPtr.obj == i) {
				gCaret = CaretFromX(src, text, FieldTextX(d, src, text, true, false, imF), gCaretPtr.mx, imF);
				if (!gCaretPtr.shift) gAnchor = gCaret;
				gDragObj = i;
			} else if (gCaretPtr.drag && gDragObj == i) {
				gCaret = CaretFromX(src, text, FieldTextX(d, src, text, true, false, imF), gCaretPtr.mx, imF);
			}
		}
		ArenaTextInputView view;
		view.text = text;
		view.focused = focused;
		view.caretOn = caretOn;
		view.textX = FieldTextX(d, src, text, focused, focused, imF);
		view.imgFont = imF;
		if (focused) {
			view.caret = gCaret;
			view.selBegin = SelMin();
			view.selEnd = SelMax();
			if (!gIme.text.empty()) view.ime = &gIme;
		}
		LRDrawArenaTextInput(d, src, view);
	}
}

void UpdateIme(bool wantIme) {
	if (wantIme != gImeOn) {
		// SetUseIMEFlag(FALSE) clears CharBuf.IMEUseFlag then RefreshIMEFlag; when a
		// MakeKeyInput field is active, IMEUseFlag_System keeps the OS HIMC attached so
		// song-select search is not left with ImmAssociateContext(NULL).
		SetUseIMEFlag(wantIme ? TRUE : FALSE);
		gImeOn = wantIme;
	}
	gIme = ArenaImeView{};
	if (gImeOn) {
		if (const IMEINPUTDATA* d = GetIMEInputData()) {
			if (d->InputString != nullptr) gIme.text = d->InputString;
			gIme.caret = d->CursorPosition;
			for (int i = 0; d->ClauseData != nullptr && i < d->ClauseNum; ++i) {
				gIme.clauses.emplace_back(d->ClauseData[i].Position, d->ClauseData[i].Length);
			}
			gIme.selClause = d->SelectClause;
			for (int i = 0; d->CandidateList != nullptr && i < d->CandidateNum; ++i) {
				gIme.candidates.emplace_back(d->CandidateList[i] != nullptr ? d->CandidateList[i] : "");
			}
			gIme.selCandidate = d->SelectCandidate;
		}
	}
	const bool hasComp = !gIme.text.empty();
	gImeBusy = hasComp || gImeHadComp;
	gImeHadComp = hasComp;
}

struct ArenaFontSpec {
	char face[256]{};
	int size = 18;
	int thick = 6;
	int type = DX_FONTTYPE_NORMAL;
	int charset = DX_CHARSET_UTF8;
	int edge = -1;
	int italic = FALSE;
};

ArenaFontSpec gArenaFontSpecs[10]{};
int gArenaFontSpecCount = 0;

int CreateFontWithFaceFallback(const ArenaFontSpec& spec) {
	std::vector<const char*> faces;
	if (spec.face[0] != '\0') faces.push_back(spec.face);
	// Config often has typo "Ariel"; always try real faces so TEXT still draws.
	faces.push_back("Arial");
	for (const CjkFace& f : kJaFaces) {
		if (const char* name = InstalledName(f)) {
			faces.push_back(name);
			break;
		}
	}
	if (const char* name = InstalledName(kKoFace)) faces.push_back(name);

	for (const char* face : faces) {
		const int fh = CreateFontToHandle(face, spec.size, spec.thick, spec.type, spec.charset, spec.edge, spec.italic);
		if (fh != -1 && CheckFontHandleValid(fh) == 1) return fh;
	}
	return -1;
}

void RebindArenaFontHandles(skstruct* sk) {
	if (sk == nullptr) return;
	const auto rebind = [sk](SkinObject& so) {
		for (int i = 0; i < so.srcSize; ++i) {
			const int idx = so.src[i].cycle;
			// Match #SRC_TEXT: index into fontHandle[] with no num_of_struct gate (0 = DxLib default).
			if (idx >= 0 && idx < 10) so.src[i].fontHandle = sk->fontHandle[idx];
		}
	};
	// #SRC_TEXT stores font index in cycle; Arena custom objects do the same.
	rebind(sk->otherObject[0]);
	rebind(sk->arenaTextInput);
	rebind(sk->arenaPlayerList);
	rebind(sk->arenaChatLog);
	rebind(sk->arenaGraph);
}

void SnapshotArenaFontSpecs(skstruct* sk) {
	gArenaFontSpecCount = 0;
	if (sk == nullptr) return;
	gArenaFontSpecCount = std::clamp(sk->num_of_struct, 0, 10);
	for (int i = 0; i < gArenaFontSpecCount; ++i) {
		ArenaFontSpec& spec = gArenaFontSpecs[i];
		spec = ArenaFontSpec{};
		if (sk->fontname.body != nullptr) {
			std::snprintf(spec.face, sizeof(spec.face), "%s", sk->fontname.body);
		}
		// Defaults match openlr2-arena.lr2skin #FONT order when CreateFont failed (e.g. "Ariel").
		spec.size = (i == 0) ? 18 : 14;
		spec.thick = (i == 0) ? 6 : 4;
		spec.type = DX_FONTTYPE_NORMAL;
		spec.charset = DX_CHARSET_UTF8;
		const int fh = sk->fontHandle[i];
		if (fh > 0 && CheckFontHandleValid(fh) == 1) {
			char name[1024]{};
			int size = 0;
			int thick = 0;
			int type = -1;
			int charset = -1;
			int edge = -1;
			int italic = FALSE;
			if (GetFontStateToHandle(name, &size, &thick, fh, &type, &charset, &edge, &italic) >= 0 && size > 0) {
				if (name[0] != '\0') std::snprintf(spec.face, sizeof(spec.face), "%s", name);
				spec.size = size;
				spec.thick = thick;
				spec.type = type;
				spec.charset = charset;
				spec.edge = edge;
				spec.italic = italic;
			}
		}
		// Replace failed/placeholder handles immediately so first frame can draw.
		if (fh <= 0 || CheckFontHandleValid(fh) != 1) {
			sk->fontHandle[i] = CreateFontWithFaceFallback(spec);
		}
	}
	RebindArenaFontHandles(sk);
}

void EnsureArenaFonts(skstruct* sk) {
	if (sk == nullptr || gArenaFontSpecCount <= 0) return;
	bool need = false;
	const int n = std::min(gArenaFontSpecCount, std::min(sk->num_of_struct, 10));
	for (int i = 0; i < n; ++i) {
		const int fh = sk->fontHandle[i];
		if (fh <= 0 || CheckFontHandleValid(fh) != 1) {
			need = true;
			break;
		}
	}
	if (!need) return;

	ReleaseCjkFallbackFonts();
	for (int i = 0; i < n; ++i) {
		const int old = sk->fontHandle[i];
		if (old > 0 && CheckFontHandleValid(old) == 1) DeleteFontToHandle(old);
		sk->fontHandle[i] = CreateFontWithFaceFallback(gArenaFontSpecs[i]);
	}
	RebindArenaFontHandles(sk);
	AttachCjkFallbackFonts(sk);
}

void AttachCjkFallbackFonts(skstruct* sk) {
	ReleaseCjkFallbackFonts();
	if (sk == nullptr) return;
	std::vector<const char*> faces;
	for (const CjkFace& f : kJaFaces) {
		if (const char* name = InstalledName(f)) {
			faces.push_back(name);
			break;
		}
	}
	if (const char* name = InstalledName(kKoFace)) faces.push_back(name);
	if (faces.empty()) return;
	for (int i = 0; i < sk->num_of_struct && i < 10; ++i) {
		const int fh = sk->fontHandle[i];
		if (fh <= 0 || CheckFontHandleValid(fh) != 1) continue;
		char name[1024]{};
		int size = 0;
		int thick = 0;
		int type = -1;
		int charset = -1;
		int edge = -1;
		int italic = FALSE;
		if (GetFontStateToHandle(name, &size, &thick, fh, &type, &charset, &edge, &italic) < 0) continue;
		// Each face only falls through to the next when it lacks the glyph (DxLib checks glyph sets only on
		// handles that have substitutes), so the chain is primary -> JA -> KO, and the last face draws the rest.
		std::vector<int> chain;
		for (const char* face : faces) {
			const int sub = CreateFontToHandle(face, size, thick, type, charset, edge, italic);
			if (sub == -1) continue;
			chain.push_back(sub);
			gFallbackFonts.push_back(sub);
		}
		for (std::size_t k = 0; k < chain.size(); ++k) {
			AddSubstitutionFontToHandle(fh, chain[k], 0, 0);
			for (std::size_t j = k + 1; j < chain.size(); ++j) AddSubstitutionFontToHandle(chain[k], chain[j], 0, 0);
		}
	}
}

void ReleaseCjkFallbackFonts() {
	for (const int h : gFallbackFonts) {
		if (CheckFontHandleValid(h) == 1) DeleteFontToHandle(h);
	}
	gFallbackFonts.clear();
}

} // namespace openlr2::arena_skin
