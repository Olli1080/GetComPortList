// Fuzz target for PortIdentification (libFuzzer with AddressSanitizer, run.ps1). The input is what a system or a device
// may report: up to three lines, taken as instance IDs, sysfs attributes and port names.

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>

#include "PortIdentification.h"

namespace
{
void require(bool condition)
{
	if (!condition) std::abort();
}

std::string_view take_line(std::string_view& text)
{
	const std::size_t end = text.find('\n');
	const std::string_view line = text.substr(0, end);
	text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
	return line;
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
	using namespace port_identification;
	std::string_view text(reinterpret_cast<const char*>(data), size);

	(void)usb_ids(text);
	(void)hex16(text);
	const std::string serial = serial_number(text);
	require(serial.empty() || (is_usb_device_node(text) && serial.find('&') == std::string::npos &&
		serial.size() < text.size() && text.substr(text.size() - serial.size()) == serial));

	// std::sort needs a strict total order, anything else lets it read outside the list
	const std::string_view a = take_line(text);
	const std::string_view b = take_line(text);
	const std::string_view c = take_line(text);
	const std::string_view names[] = {a, b, c};
	for (const std::string_view x : names)
	{
		require(!port_less(x, x));
		for (const std::string_view y : names)
		{
			require(!(port_less(x, y) && port_less(y, x)));
			require(x == y || port_less(x, y) || port_less(y, x));
			for (const std::string_view z : names)
				require(!(port_less(x, y) && port_less(y, z)) || port_less(x, z));
		}
	}
	return 0;
}
