#ifndef __NX_ERROR_H__
#define __NX_ERROR_H__

// NitroX::Error -- the one exception type the NitroX library throws.
//
// Until 2026-12 the library threw bare `std::string` (~200 sites) and, in a
// handful of places, `const char*`. Neither is a std::exception, so a
// caller had to know the house style to catch anything at all, and a
// `catch (const std::string&)` silently missed the `const char*` throws. A public API
// should not throw std::string, so every library throw now raises this.
//
// what() returns the message exactly as the old std::string carried it --
// "Error in NxSwap::Pv : ..." -- so the text Excel shows does not change.
//
// Context: an optional second string saying *what* the failure was about (the
// instrument, tenor or quote), which a caller can also add while the error
// unwinds, with WithContext, at the level that knows it. what() then reads
// "<message> [<context>]"; Message() and Context() give the two parts.
//
// final: WithContext returns an Error by value, which would slice a subclass.

#include <stdexcept>
#include <string>

namespace NitroX
{
	class Error final : public std::runtime_error
	{
	public:
		/// A failure with no instrument context. what() == message.
		explicit Error(const std::string & message)
			: std::runtime_error(message), mMessage(message) {}

		/// A failure about `context` (e.g. "EUR 5Y swap"). Empty context is the
		/// same as the one-argument form.
		Error(const std::string & message, const std::string & context)
			: std::runtime_error(Compose(message, context)),
			  mMessage(message), mContext(context) {}

		/// The failure, without the context.
		const std::string & Message() const noexcept { return mMessage; }

		/// What the failure was about; empty when the thrower did not know.
		const std::string & Context() const noexcept { return mContext; }

		/// The same failure, with `context` added outermost-last: a bootstrap
		/// that catches a pricing error can say which pillar it was on.
		/// Reason: the thrower deep in a pricer rarely knows the quote it was
		/// called for; the caller that does adds it here and rethrows.
		Error WithContext(const std::string & context) const
		{
			if(context.empty())return *this;
			return Error(mMessage, mContext.empty() ? context : mContext + ", " + context);
		}

	private:
		static std::string Compose(const std::string & message, const std::string & context)
		{
			return context.empty() ? message : message + " [" + context + "]";
		}

		std::string mMessage;
		std::string mContext;
	};
}

#endif /* __NX_ERROR_H__ */
