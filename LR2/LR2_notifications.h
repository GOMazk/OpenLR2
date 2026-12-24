#pragma once

#include <chrono>
#include <deque>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace openlr2 {

class Notifications {
	using Clock = std::chrono::steady_clock;

public:
	struct Message {
		std::string text;
		Clock::duration remaining = std::chrono::milliseconds(3500);
	};

	void Post(std::string text) {
		if (text.empty()) return;
		std::lock_guard lock(mutex);
		if (pending.size() == 32) pending.pop_front();
		pending.push_back(std::move(text));
	}

	std::span<const Message> Update(bool hidden, Clock::time_point now = Clock::now()) {
		if (previous) {
			for (auto& message : visible) message.remaining -= now - *previous;
			std::erase_if(visible, [](const Message& m) { return m.remaining <= Clock::duration::zero(); });
		}
		if (hidden) {
			previous.reset();
			return {};
		}
		previous = now;
		std::lock_guard lock(mutex);
		while (!pending.empty() && visible.size() < 4) {
			visible.push_back({std::move(pending.front())});
			pending.pop_front();
		}
		return visible;
	}

private:
	std::mutex mutex;
	std::deque<std::string> pending;
	std::vector<Message> visible;
	std::optional<Clock::time_point> previous;
};

} // namespace openlr2
