#include "PortIdentification.h"

#include <algorithm>
#include <fstream>
#include <system_error>

namespace port_identification
{
namespace
{
	bool is_digit(char c) { return c >= '0' && c <= '9'; }

	char upper(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

	/* Where `what` (written in capitals) starts in `text`, ignoring case */
	std::size_t find_ignoring_case(std::string_view text, std::string_view what)
	{
		const auto found = std::search(text.begin(), text.end(), what.begin(), what.end(),
			[](char a, char b) { return upper(a) == b; });
		return found == text.end() ? std::string_view::npos : static_cast<std::size_t>(found - text.begin());
	}

	std::optional<std::uint16_t> four_hex_digits(std::string_view text)
	{
		if (text.size() < 4) return std::nullopt;
		unsigned value = 0;
		for (std::size_t i = 0; i < 4; ++i)
		{
			const char c = upper(text[i]);
			if (is_digit(c)) value = value * 16 + static_cast<unsigned>(c - '0');
			else if (c >= 'A' && c <= 'F') value = value * 16 + static_cast<unsigned>(c - 'A' + 10);
			else return std::nullopt;
		}
		return static_cast<std::uint16_t>(value);
	}

	std::optional<std::uint16_t> after(std::string_view text, std::string_view label)
	{
		const std::size_t found = find_ignoring_case(text, label);
		if (found == std::string_view::npos) return std::nullopt;
		return four_hex_digits(text.substr(found + label.size()));
	}

	/* The first line of a sysfs attribute without surrounding blanks, empty when there is no such file */
	std::string read_attribute(const std::filesystem::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		if (!stream) return {};
		char buffer[256] = {};
		stream.read(buffer, sizeof(buffer));
		std::string_view text(buffer, static_cast<std::size_t>(stream.gcount()));
		text = text.substr(0, text.find_first_of(std::string_view("\r\n\0", 3)));
		const std::size_t begin = text.find_first_not_of(" \t");
		if (begin == std::string_view::npos) return {};
		return std::string(text.substr(begin, text.find_last_not_of(" \t") - begin + 1));
	}
} // namespace

std::optional<UsbIds> usb_ids(std::string_view instance_id)
{
	const auto vendor = after(instance_id, "VID_");
	const auto product = after(instance_id, "PID_");
	if (!vendor || !product) return std::nullopt;
	return UsbIds{*vendor, *product};
}

bool is_usb_device_node(std::string_view instance_id)
{
	return find_ignoring_case(instance_id, "USB\\") == 0 && usb_ids(instance_id) &&
		find_ignoring_case(instance_id, "&MI_") == std::string_view::npos;
}

std::string serial_number(std::string_view instance_id)
{
	if (!is_usb_device_node(instance_id)) return {};
	const std::size_t separator = instance_id.rfind('\\');
	if (separator == 3) return {}; /* only "USB\...", no instance part */
	const std::string_view instance = instance_id.substr(separator + 1);
	if (instance.find('&') != std::string_view::npos) return {};
	return std::string(instance);
}

std::optional<std::uint16_t> hex16(std::string_view text)
{
	const std::size_t end = text.find_last_not_of(" \t\r\n");
	if (end != 3) return std::nullopt;
	return four_hex_digits(text);
}

bool port_less(std::string_view a, std::string_view b)
{
	std::size_t i = 0;
	std::size_t j = 0;
	while (i < a.size() && j < b.size())
	{
		if (is_digit(a[i]) && is_digit(b[j]))
		{
			const std::size_t a_end = std::min(a.find_first_not_of("0123456789", i), a.size());
			const std::size_t b_end = std::min(b.find_first_not_of("0123456789", j), b.size());
			std::string_view x = a.substr(i, a_end - i);
			std::string_view y = b.substr(j, b_end - j);
			x.remove_prefix(std::min(x.find_first_not_of('0'), x.size()));
			y.remove_prefix(std::min(y.find_first_not_of('0'), y.size()));
			if (x.size() != y.size()) return x.size() < y.size();
			if (x != y) return x < y;
			i = a_end;
			j = b_end;
		}
		else
		{
			if (a[i] != b[j]) return a[i] < b[j];
			++i;
			++j;
		}
	}
	const bool a_has_more = i < a.size();
	const bool b_has_more = j < b.size();
	if (a_has_more != b_has_more) return b_has_more;
	return a < b; /* "COM01" and "COM1" */
}

SysfsDevice read_sysfs(const std::filesystem::path& device_directory)
{
	SysfsDevice device;
	std::filesystem::path directory = device_directory;
	/* a tty sits one to three levels below its USB device */
	for (int level = 0; level < 4 && !directory.empty(); ++level, directory = directory.parent_path())
	{
		std::error_code error;
		if (!std::filesystem::exists(directory / "idVendor", error)) continue;
		const auto vendor = hex16(read_attribute(directory / "idVendor"));
		const auto product = hex16(read_attribute(directory / "idProduct"));
		if (vendor && product) device.ids = UsbIds{*vendor, *product};
		device.serial_number = read_attribute(directory / "serial");
		device.manufacturer = read_attribute(directory / "manufacturer");
		device.product = read_attribute(directory / "product");
		break;
	}
	return device;
}
} // namespace port_identification
