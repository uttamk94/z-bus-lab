// SPDX-License-Identifier: Apache-2.0

#pragma once

namespace zb {

/** @brief Log severity level. */
enum class Lv { V, D, I, W, E, C, F };

/** @brief Universal static logging API. */
class Log {
public:
	/** @brief Set minimum level. */
	static void set(Lv lv);

	/** @brief Get minimum level. */
	static Lv get();

	/** @brief Verbose log. */
	template <typename... A> static void v(const char *tag, const char *fmt, A... a)
	{
		send(Lv::V, tag, fmt, a...);
	}

	/** @brief Debug log. */
	template <typename... A> static void d(const char *tag, const char *fmt, A... a)
	{
		send(Lv::D, tag, fmt, a...);
	}

	/** @brief Info log. */
	template <typename... A> static void i(const char *tag, const char *fmt, A... a)
	{
		send(Lv::I, tag, fmt, a...);
	}

	/** @brief Warn log. */
	template <typename... A> static void w(const char *tag, const char *fmt, A... a)
	{
		send(Lv::W, tag, fmt, a...);
	}

	/** @brief Error log. */
	template <typename... A> static void e(const char *tag, const char *fmt, A... a)
	{
		send(Lv::E, tag, fmt, a...);
	}

	/** @brief Critical log. */
	template <typename... A> static void c(const char *tag, const char *fmt, A... a)
	{
		send(Lv::C, tag, fmt, a...);
	}

	/** @brief Fatal log (flushes). */
	template <typename... A> static void f(const char *tag, const char *fmt, A... a)
	{
		send(Lv::F, tag, fmt, a...);
	}

private:
	/** @brief Format and emit message. */
	static void send(Lv lv, const char *tag, const char *fmt, ...);

	static Lv min_;
};

} // namespace zb
