#pragma once

#include <chrono>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace openlr2 {

class Notifications {
	using Clock = std::chrono::steady_clock;

	struct Message {
		std::string text;
		Clock::duration remaining = std::chrono::milliseconds(3500);
	};

public:
	void Post(std::string text) {
		if (text.empty()) return;
		std::lock_guard lock(mutex);
		if (pending.size() == 32) pending.pop_front();
		pending.push_back(std::move(text));
	}

	void Update(bool hidden, std::vector<std::string>& out, Clock::time_point now = Clock::now()) {
		if (previous) {
			for (auto& message : visible) message.remaining -= now - *previous;
			std::erase_if(visible, [](const Message& m) { return m.remaining <= Clock::duration::zero(); });
		}
		if (hidden) {
			previous.reset();
			out.clear();
			return;
		}
		previous = now;
		{
			std::lock_guard lock(mutex);
			while (!pending.empty() && visible.size() < 4) {
				visible.push_back({std::move(pending.front())});
				pending.pop_front();
			}
		}
		out.resize(visible.size());
		for (std::size_t i = 0; i < visible.size(); ++i) out[i] = visible[i].text;
	}

private:
	std::mutex mutex;
	std::deque<std::string> pending;
	std::vector<Message> visible;
	std::optional<Clock::time_point> previous;
};

} // namespace openlr2
