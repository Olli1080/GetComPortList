// Tests without a framework: every failed check is printed, the exit code is their number.

#ifdef _MSC_VER
#include <crtdbg.h>
#include <cstdlib>
#endif

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "GetComPortList.h"
#include "PortIdentification.h"

namespace
{
int failures = 0;
}

#define CHECK(condition) \
	do { if (!(condition)) { ++failures; std::cerr << __FILE__ << "(" << __LINE__ << "): " #condition << std::endl; } } while (false)

namespace
{
using namespace port_identification;

void windows_instance_ids()
{
	const auto ftdi_device = usb_ids(R"(USB\VID_0403&PID_6001\A50285BI)");
	CHECK(ftdi_device && ftdi_device->vendor == 0x0403 && ftdi_device->product == 0x6001);
	CHECK(is_usb_device_node(R"(USB\VID_0403&PID_6001\A50285BI)"));
	CHECK(serial_number(R"(USB\VID_0403&PID_6001\A50285BI)") == "A50285BI");

	// FTDI's own driver: the ids are there, the serial number is the parent's
	const auto ftdi_port = usb_ids(R"(FTDIBUS\VID_0403+PID_6001+A50285BIA\0000)");
	CHECK(ftdi_port && ftdi_port->vendor == 0x0403);
	CHECK(!is_usb_device_node(R"(FTDIBUS\VID_0403+PID_6001+A50285BIA\0000)"));
	CHECK(serial_number(R"(FTDIBUS\VID_0403+PID_6001+A50285BIA\0000)").empty());

	// an interface of a composite device
	CHECK(usb_ids(R"(USB\VID_2341&PID_8036&MI_00\7&2a1b&0&0000)"));
	CHECK(!is_usb_device_node(R"(USB\VID_2341&PID_8036&MI_00\7&2a1b&0&0000)"));

	// a device without a serial number: Windows makes up the instance part
	CHECK(is_usb_device_node(R"(USB\VID_0E8D&PID_0003\5&1F1B5891&0&7)"));
	CHECK(serial_number(R"(USB\VID_0E8D&PID_0003\5&1F1B5891&0&7)").empty());

	CHECK(usb_ids(R"(usb\vid_0403&pid_6001\abc)"));
	for (const char* id : {"", "VID_", "VID_0403", "PID_6001", "VID_04&PID_6001", "VID_04G3&PID_6001", R"(ACPI\PNP0501\1)",
		R"(BTHENUM\{00001101}_VID&0001000F_PID&1200\7)", "USB\\"})
		CHECK(!usb_ids(id));
	CHECK(serial_number(R"(USB\VID_0403&PID_6001)").empty());
}

void sysfs_numbers_and_order()
{
	CHECK(hex16("0403\n") == 0x0403);
	CHECK(hex16("ffff") == 0xFFFF);
	for (const char* text : {"", "\n", "403", "04030", "04 3", "wxyz"}) CHECK(!hex16(text));

	std::vector<std::string> ports{"COM10", "COM2", "COM1", "/dev/ttyUSB10", "/dev/ttyUSB9", "COM256"};
	std::sort(ports.begin(), ports.end(), port_less);
	CHECK((ports == std::vector<std::string>{"/dev/ttyUSB9", "/dev/ttyUSB10", "COM1", "COM2", "COM10", "COM256"}));
}

void sysfs_tree()
{
	namespace fs = std::filesystem;
	const fs::path root = fs::temp_directory_path() / "getcomportlist_test";
	fs::remove_all(root);
	const fs::path usb = root / "1-1";
	const fs::path tty = usb / "interface0" / "ttyUSB0"; // sysfs calls it "1-1:1.0", Windows has no ':' in names
	fs::create_directories(tty);
	std::ofstream(usb / "idVendor") << "0403\n";
	std::ofstream(usb / "idProduct") << "6001\n";
	std::ofstream(usb / "serial") << "A50285BI\n";
	std::ofstream(usb / "product") << "  FT232R USB UART \n";

	const SysfsDevice device = read_sysfs(tty);
	CHECK(device.ids && device.ids->vendor == 0x0403 && device.ids->product == 0x6001);
	CHECK(device.serial_number == "A50285BI");
	CHECK(device.product == "FT232R USB UART");
	CHECK(device.manufacturer.empty());
	CHECK(!read_sysfs(root / "nothing" / "here").ids);
	fs::remove_all(root);
}

// Whatever this computer has: every port the identification reports has a name, and they are in order
void this_computer()
{
	const auto ports = GetComPortList::get_serial_port_info();
	for (std::size_t i = 0; i < ports.size(); ++i)
	{
		CHECK(!ports[i].port.empty());
		CHECK(i == 0 || !port_less(ports[i].port, ports[i - 1].port));
	}
	std::cout << ports.size() << " serial port(s) on this computer" << std::endl;
}
} // namespace

int main()
{
#ifdef _MSC_VER
	// a failing test writes to the console, it does not stop at a window nobody may see
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	for (const int report : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT})
	{
		_CrtSetReportMode(report, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(report, _CRTDBG_FILE_STDERR);
	}
#endif
	try
	{
		windows_instance_ids();
		sysfs_numbers_and_order();
		sysfs_tree();
		this_computer();
	}
	catch (const std::exception& e)
	{
		std::cerr << "exception: " << e.what() << std::endl;
		return 1;
	}
	std::cout << (failures == 0 ? "all checks passed" : "checks failed") << std::endl;
	return failures;
}
