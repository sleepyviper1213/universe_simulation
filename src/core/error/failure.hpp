#pragma once

#include <string>
#include <system_error>
#include <type_traits>

namespace universe_simulation {

/**
 * \brief An error as data: which thing went wrong, and the facts a message
 * about it needs, with no sentence built yet.
 *
 * Each module has its own \p Kind enum and spells it out in a
 * `format_as(const Failure<Kind> &)` beside the enum. The failing site only
 * records what it knows; the wording lives in one place and is produced where
 * text is needed. See core/utils/parse_integer.hpp for an example.
 */
template <typename Kind>
	requires std::is_scoped_enum_v<Kind>
struct [[nodiscard("a dropped error is never reported")]] Failure {
	/// What went wrong, as one of the module's error kinds.
	Kind kind;
	/// What the system said, when a call failed.
	std::error_code cause{};
	/// Text from outside that the message quotes. Data, not a message.
	// NOLINTNEXTLINE(readability-redundant-member-init): -Wmissing-designated-field-initializers
	std::string quoted{};

	/// Equal when every field is.
	friend bool operator==(const Failure &, const Failure &) = default;
};

} // namespace universe_simulation
