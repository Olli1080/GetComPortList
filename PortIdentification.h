/*
What can be read out of the text the system reports about a serial port. No system calls apart from reading files, so it is
tested and fuzzed everywhere. Part of the text comes from the plugged in device itself: nothing here may trust it.
*/
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace port_identification
{
struct UsbIds
{
	std::uint16_t vendor = 0;
	std::uint16_t product = 0;
};

/* Vendor and product of a Windows device instance ID such as "USB\VID_0403&PID_6001\A50285BI" or
   "FTDIBUS\VID_0403+PID_6001+A50285BIA\0000" */
std::optional<UsbIds> usb_ids(std::string_view instance_id);

/* Whether the ID is of a USB device itself, not of one of its interfaces or of a driver's child device */
bool is_usb_device_node(std::string_view instance_id);

/* The serial number in the ID of a USB device node. Empty when the device has none, Windows then makes up an ID with '&' */
std::string serial_number(std::string_view instance_id);

/* Four hex digits as sysfs writes them ("0403\n") */
std::optional<std::uint16_t> hex16(std::string_view text);

/* Numbers in a port name compare as numbers: COM2 before COM10 */
bool port_less(std::string_view a, std::string_view b);

struct SysfsDevice
{
	std::optional<UsbIds> ids;
	std::string serial_number;
	std::string manufacturer;
	std::string product;
};

/* The USB device a sysfs tty device directory belongs to: the directory itself or one of its parents with "idVendor" */
SysfsDevice read_sysfs(const std::filesystem::path& device_directory);
} // namespace port_identification
