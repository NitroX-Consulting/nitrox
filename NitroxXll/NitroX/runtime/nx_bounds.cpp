// The length agreements the model declares between arguments.
//
// Backend-independent on purpose: this is the model's own rule, not
// something an XLOPER or a test double has an opinion about, so every
// backend inherits it rather than reimplementing it.
//
// XLL+ enforced these before a body ever ran, and the bodies were written
// assuming it. nxPolyReg.Init walks X and subscripts Y and W with the same
// index; nxIrOptionCalib.CreateSabrCube indexes three matrices by an
// expiry/tenor pair taken from two vectors. Losing the check in the port
// would have turned each of those into an out-of-bounds read reachable from
// a cell formula -- which is why this landed with the first category whose
// body depends on it rather than later.

#include "nx_host.h"
#include "NX_Error.h"

#include <string>

namespace nx {

void require_same_length(const char* bound,
						 std::initializer_list<std::pair<const char*, std::size_t>> args)
{
	if (args.size() < 2)
		return;

	const std::size_t expected = args.begin()->second;
	for (const auto& arg : args)
	{
		if (arg.second == expected)
			continue;

		// Reason: naming every argument in the group and its length is the
		// difference between a message someone can act on and one that sends
		// them looking. The bound's own name is included because that is
		// what the model calls the relationship.
		std::string message = std::string("Error : these arguments must have the same "
										  "length (")
							+ bound + ") : ";
		bool first = true;
		for (const auto& each : args)
		{
			if (!first)
				message += ", ";
			first = false;
			message += std::string(each.first) + " has " + std::to_string(each.second);
		}
		message += ".";
		throw NitroX::Error(message);
	}
}

void require_exact_length(const char* argument, std::size_t actual, std::size_t expected)
{
	if (actual == expected)
		return;

	throw NitroX::Error(std::string("Error : argument ") + argument + " must have exactly "
		+ std::to_string(expected) + " values, not " + std::to_string(actual) + ".");
}

}  // namespace nx
