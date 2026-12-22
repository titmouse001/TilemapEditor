#include "HelpWindow.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <vector>

namespace {
	constexpr int kPadding = 14;
	constexpr int kScrollBarWidth = 14;
	constexpr int kFooterHeight = 26;
	constexpr int kBulletIndent = 18;

	const SDL_Color kBackground = { 38, 40, 52, 255 };
	const SDL_Color kBodyColor = { 226, 226, 232, 255 };
	const SDL_Color kHeadingColor = { 255, 214, 90, 255 };
	const SDL_Color kHighlightColor = { 120, 220, 255, 255 };
	const SDL_Color kFooterColor = { 160, 164, 180, 255 };

	struct TextSpan {
		std::string text;
		bool highlighted = false;
	};

	// Keeps styled spans in sync with m_Lines without needing header changes.
	std::vector<std::vector<TextSpan>> g_LineSpans;

	void appendSpan(std::vector<TextSpan>& spans, const std::string& text, bool highlighted) {
		if (text.empty()) return;
		if (!spans.empty() && spans.back().highlighted == highlighted) {
			spans.back().text += text;
		}
		else {
			spans.push_back({ text, highlighted });
		}
	}

	// Strips '{' and '}' from a single token while tracking brace depth across tokens.
	std::vector<TextSpan> parseToken(const std::string& token, int& braceDepth) {
		std::vector<TextSpan> spans;
		std::string chunk;
		for (char c : token) {
			if (c == '{') {
				appendSpan(spans, chunk, braceDepth > 0);
				chunk.clear();
				++braceDepth;
			}
			else if (c == '}' && braceDepth > 0) {
				appendSpan(spans, chunk, true);
				chunk.clear();
				--braceDepth;
			}
			else {
				chunk.push_back(c);
			}
		}
		appendSpan(spans, chunk, braceDepth > 0);
		return spans;
	}

	std::string flattenSpans(const std::vector<TextSpan>& spans) {
		std::string out;
		for (const TextSpan& s : spans) out += s.text;
		return out;
	}
}

SDL_WindowID HelpWindow::eventWindowID(const SDL_Event& e) {
	if (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST)
		return e.window.windowID;
	switch (e.type) {
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP: return e.key.windowID;
	case SDL_EVENT_TEXT_INPUT: return e.text.windowID;
	case SDL_EVENT_MOUSE_MOTION: return e.motion.windowID;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP: return e.button.windowID;
	case SDL_EVENT_MOUSE_WHEEL: return e.wheel.windowID;
	default: return 0;
	}
}

bool HelpWindow::open(SDL_Window* parent, const std::string& fontPath, float fontSize) {
	if (m_Window) {
		SDL_RaiseWindow(m_Window);
		return true;
	}
	m_Window = SDL_CreateWindow("Map Editor - Help", 760, 600, SDL_WINDOW_RESIZABLE);
	if (!m_Window) {
		SDL_Log("Couldn't create the help window: %s", SDL_GetError());
		return false;
	}
	m_Renderer = SDL_CreateRenderer(m_Window, nullptr);
	if (!m_Renderer ||
		!m_Body.init(m_Renderer, fontPath, fontSize) ||
		!m_Heading.init(m_Renderer, fontPath, fontSize + 6.0f)) {
		SDL_Log("Couldn't set up the help window: %s", SDL_GetError());
		close();
		return false;
	}
	SDL_SetRenderDrawBlendMode(m_Renderer, SDL_BLENDMODE_BLEND);
	SDL_SetWindowMinimumSize(m_Window, 320, 200);
	// A child window always stays in front of the editor window.
	if (parent) {
		SDL_SetWindowParent(m_Window, parent);
		int px = 0, py = 0, pw = 0, ph = 0;
		SDL_GetWindowPosition(parent, &px, &py);
		SDL_GetWindowSize(parent, &pw, &ph);
		const int w = std::clamp(pw - 60, 360, 760);
		const int h = std::clamp(ph - 60, 260, 640);
		SDL_SetWindowSize(m_Window, w, h);
		SDL_SetWindowPosition(m_Window, px + (pw - w) / 2, py + (ph - h) / 2);
	}
	m_Scroll = 0;
	m_LayoutWidth = -1;
	m_DraggingThumb = false;
	SDL_ShowWindow(m_Window);
	SDL_RaiseWindow(m_Window);
	return true;
}

void HelpWindow::close() {
	m_Body.shutdown();
	m_Heading.shutdown();
	if (m_Renderer) {
		SDL_DestroyRenderer(m_Renderer);
		m_Renderer = nullptr;
	}
	if (m_Window) {
		SDL_Window* parent = SDL_GetWindowParent(m_Window);
		SDL_DestroyWindow(m_Window);
		m_Window = nullptr;
		if (parent) SDL_RaiseWindow(parent); // give the editor the focus back
	}
	m_Lines.clear();
	g_LineSpans.clear();
	m_LayoutWidth = -1;
}

// ---- layout ---------------------------------------------------------------------------------
int HelpWindow::viewHeight() const {
	return std::max(1, m_WinH - kFooterHeight);
}

int HelpWindow::getMaxScroll() {
	if (!m_Window) return 0;
	SDL_GetWindowSize(m_Window, &m_WinW, &m_WinH);
	layoutText(std::max(100, m_WinW - kScrollBarWidth - 2 * kPadding));
	return std::max(0, m_ContentHeight - viewHeight());
}

// Word wraps the help text to 'width' pixels and parses {highlighted} runs.
void HelpWindow::layoutText(int width) {
	if (width == m_LayoutWidth) return;
	m_LayoutWidth = width;
	m_Lines.clear();
	g_LineSpans.clear();

	const int bodyHeight = m_Body.lineHeight() + 3;
	const int headingHeight = m_Heading.lineHeight() + 3;
	int y = kPadding;

	for (const HelpLine& item : getHelpText()) {
		if (item.style == HelpStyle::Blank) {
			y += bodyHeight;
			continue;
		}
		const bool heading = (item.style == HelpStyle::Heading);
		const bool bullet = (item.style == HelpStyle::Bullet);
		TextRenderer& font = heading ? m_Heading : m_Body;
		const int lineHeight = heading ? headingHeight : bodyHeight;
		const int indent = bullet ? kBulletIndent : 0;
		const int available = width - indent;
		if (heading) y += lineHeight / 2; // a little air above a heading

		std::istringstream words(item.text);
		std::string word;
		std::vector<TextSpan> currentSpans;
		std::string currentPlain;
		int braceDepth = 0;
		bool first = true;

		auto flush = [&]() {
			Line line;
			line.text = currentPlain;
			line.style = item.style;
			line.x = kPadding + indent;
			line.y = y;

			std::vector<TextSpan> lineSpans;
			if (bullet && first) {
				line.text = "- " + line.text;
				line.x -= 12;
				appendSpan(lineSpans, "- ", false);
			}
			for (const TextSpan& s : currentSpans) {
				appendSpan(lineSpans, s.text, s.highlighted);
			}

			m_Lines.push_back(line);
			g_LineSpans.push_back(std::move(lineSpans));
			y += lineHeight;
			first = false;
			currentSpans.clear();
			currentPlain.clear();
			};

		while (words >> word) {
			const bool spaceInsideBraces = (braceDepth > 0);
			std::vector<TextSpan> tokenSpans = parseToken(word, braceDepth);
			const std::string tokenPlain = flattenSpans(tokenSpans);
			const std::string attempt = currentPlain.empty()
				? tokenPlain
				: currentPlain + " " + tokenPlain;

			if (!currentPlain.empty() && font.measureString(attempt) > available) {
				flush();
				currentSpans = std::move(tokenSpans);
				currentPlain = tokenPlain;
			}
			else {
				if (!currentPlain.empty()) {
					appendSpan(currentSpans, " ", spaceInsideBraces);
					currentPlain += " ";
				}
				for (const TextSpan& s : tokenSpans) {
					appendSpan(currentSpans, s.text, s.highlighted);
				}
				currentPlain += tokenPlain;
			}
		}
		if (!currentPlain.empty()) flush();
		y += heading ? 2 : (bullet ? 3 : 6);
	}
	m_ContentHeight = y + kPadding;
}

// ---- scrolling ------------------------------------------------------------------------------
void HelpWindow::setScroll(int pixels) {
	m_Scroll = std::clamp(pixels, 0, getMaxScroll());
}

void HelpWindow::scrollBy(int pixels) {
	setScroll(m_Scroll + pixels);
}

SDL_FRect HelpWindow::thumbRect() {
	const float trackH = (float)viewHeight();
	const int maxScroll = std::max(1, m_ContentHeight - viewHeight());
	const float thumbH = std::clamp(trackH * trackH / (float)std::max(m_ContentHeight, 1), 28.0f, trackH);
	const float thumbY = (trackH - thumbH) * (float)m_Scroll / (float)maxScroll;
	return { (float)(m_WinW - kScrollBarWidth + 2), thumbY, (float)(kScrollBarWidth - 4), thumbH };
}

void HelpWindow::handleEvent(const SDL_Event& e) {
	if (!m_Window) return;
	const int line = std::max(1, m_Body.lineHeight() + 3);
	const int page = std::max(line, viewHeight() - 2 * line);
	switch (e.type) {
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		close();
		return;
	case SDL_EVENT_KEY_DOWN:
		switch (e.key.key) {
		case SDLK_ESCAPE:
		case SDLK_F1: close(); return;
		case SDLK_UP: scrollBy(-line); break;
		case SDLK_DOWN: scrollBy(line); break;
		case SDLK_PAGEUP: scrollBy(-page); break;
		case SDLK_PAGEDOWN:
		case SDLK_SPACE: scrollBy(page); break;
		case SDLK_HOME: setScroll(0); break;
		case SDLK_END: setScroll(getMaxScroll()); break;
		}
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		scrollBy((int)std::lround(-e.wheel.y * 3.0f * line));
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		if (e.button.button == SDL_BUTTON_LEFT &&
			e.button.x >= m_WinW - kScrollBarWidth &&
			e.button.y < viewHeight()) {
			const SDL_FRect thumb = thumbRect();
			if (e.button.y >= thumb.y && e.button.y < thumb.y + thumb.h) {
				m_DraggingThumb = true;
				m_GrabOffset = e.button.y - thumb.y;
			}
			else {
				scrollBy(e.button.y < thumb.y ? -page : page); // click on the track = page up / down
			}
		}
		break;
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (e.button.button == SDL_BUTTON_LEFT) m_DraggingThumb = false;
		break;
	case SDL_EVENT_MOUSE_MOTION:
		if (m_DraggingThumb) {
			const SDL_FRect thumb = thumbRect();
			const float travel = (float)viewHeight() - thumb.h;
			if (travel > 0) {
				const float fraction = std::clamp((e.motion.y - m_GrabOffset) / travel, 0.0f, 1.0f);
				setScroll((int)std::lround(fraction * (float)getMaxScroll()));
			}
		}
		break;
	}
}
// ---- drawing --------------------------------------------------------------------------------
void HelpWindow::render() {
	if (!m_Window || !m_Renderer) return;
	SDL_GetWindowSize(m_Window, &m_WinW, &m_WinH);
	layoutText(std::max(100, m_WinW - kScrollBarWidth - 2 * kPadding));
	m_Scroll = std::clamp(m_Scroll, 0, std::max(0, m_ContentHeight - viewHeight()));
	SDL_SetRenderDrawColor(m_Renderer, kBackground.r, kBackground.g, kBackground.b, 255);
	SDL_RenderClear(m_Renderer);
	// text
	const SDL_Rect clip = { 0, 0, m_WinW - kScrollBarWidth, viewHeight() };
	SDL_SetRenderClipRect(m_Renderer, &clip);
	for (std::size_t i = 0; i < m_Lines.size(); ++i) {
		const Line& line = m_Lines[i];
		const int y = line.y - m_Scroll;
		if (y > viewHeight() || y < -m_Heading.lineHeight() * 2) continue;
		TextRenderer& font = (line.style == HelpStyle::Heading) ? m_Heading : m_Body;
		const SDL_Color baseColor = (line.style == HelpStyle::Heading) ? kHeadingColor : kBodyColor;
		float x = (float)line.x;
		for (const TextSpan& span : g_LineSpans[i]) {
			const SDL_Color color = span.highlighted ? kHighlightColor : baseColor;
			font.draw(span.text, x, (float)y, color);
			x += (float)font.measureString(span.text);
		}
	}
	SDL_SetRenderClipRect(m_Renderer, nullptr);
	// scroll bar
	const SDL_FRect track = { (float)(m_WinW - kScrollBarWidth), 0, (float)kScrollBarWidth, (float)viewHeight() };
	SDL_SetRenderDrawColor(m_Renderer, 24, 25, 34, 255);
	SDL_RenderFillRect(m_Renderer, &track);
	if (m_ContentHeight > viewHeight()) {
		const SDL_FRect thumb = thumbRect();
		SDL_SetRenderDrawColor(
			m_Renderer,
			m_DraggingThumb ? 190 : 130,
			m_DraggingThumb ? 190 : 134,
			m_DraggingThumb ? 210 : 160,
			255
		);
		SDL_RenderFillRect(m_Renderer, &thumb);
	}
	// footer
	const SDL_FRect footer = { 0, (float)viewHeight(), (float)m_WinW, (float)kFooterHeight };
	SDL_SetRenderDrawColor(m_Renderer, 24, 25, 34, 255);
	SDL_RenderFillRect(m_Renderer, &footer);
	m_Body.draw("Wheel / arrows / PgUp / PgDn to scroll Esc or F1 to close", 10.0f, footer.y + 3, kFooterColor);
	SDL_RenderPresent(m_Renderer);
}