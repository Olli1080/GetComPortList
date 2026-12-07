/*
Copyright © 2022 Nicholas J. Kinar
Permission is hereby granted, free of charge, to any person
obtaining a copy of this software and associated documentation
files (the “Software”), to deal in the Software without
restriction, including without limitation the rights to use,
copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following
conditions:
The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
OTHER DEALINGS IN THE SOFTWARE.
*/

#include <iostream>
#include <string>
#include <cstdint>
#include <algorithm>
#if defined (_WIN32) || defined( _WIN64)
#include <windows.h>
#include <initguid.h> /* before the headers below, so their GUIDs and property keys are defined here */
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devpkey.h>
#pragma warning(push)
#pragma warning(disable : 4005) /* ntddser.h defines macros of windows.h a second time */
#include <ntddser.h>
#pragma warning(pop)
#ifdef _MSC_VER
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "advapi32.lib")
#endif
#endif
#if defined (__linux__)
#include <filesystem>
#endif
#if defined(__APPLE__)
#include <stdio.h>
#include <regex>
#include <filesystem>
#endif
#include "GetComPortList.h"
#include "PortIdentification.h"


/*
A simple class to enumerate COM ports on Windows, Linux and Mac OS X
REFERENCES:
https://stackoverflow.com/questions/2674048/what-is-proper-way-to-detect-all-available-serial-ports-on-windows
https://stackoverflow.com/questions/15342804/c-linux-detect-all-serial-ports
https://stackoverflow.com/questions/52164723/how-to-execute-a-command-and-get-return-code-stdout-and-stderr-of-command-in-c
https://stackoverflow.com/questions/3815211/mac-command-line-list-available-serial-ports
*/


GetComPortList::GetComPortList()
= default;


std::vector<std::string> GetComPortList::get_list_serial_ports()
{
	std::vector<std::string> port_list;
#if defined (_WIN32) || defined( _WIN64)
	const uint32_t CHAR_NUM = 1024;
	const uint32_t MAX_PORTS = 255;
	const std::string COM_STR = "COM";
	char path[CHAR_NUM];
	for (uint32_t k = 0; k < MAX_PORTS; k++)
	{
		std::string port_name = COM_STR + std::to_string(k);
		DWORD test = QueryDosDeviceA(port_name.c_str(), path, CHAR_NUM);
		if (test == 0) continue;
		port_list.push_back(port_name);
	}
#endif
#if defined (__linux__)
	namespace fs = std::filesystem;
    const std::string DEV_PATH = "/dev/serial/by-id";
    try
    {
        fs::path p(DEV_PATH);
        if (!fs::exists(DEV_PATH)) return port_list;
        for (fs::directory_entry de: fs::directory_iterator(p))
        {
            if (fs::is_symlink(de.symlink_status()))
            {
                fs::path symlink_points_at = fs::read_symlink(de);
                port_list.push_back(std::string("/dev/")+symlink_points_at.filename().c_str());
            }
        }
    }
    catch (const fs::filesystem_error &ex) {}
#endif
#if defined(__APPLE__)
	namespace fs = std::filesystem;
	const std::string DEV_PATH = "/dev";
	const std::regex base_regex(R"(\/dev\/(tty|cu)\..*)");
    try
    {
        fs::path p(DEV_PATH);
        if (!fs::exists(DEV_PATH)) return port_list;
        for (fs::directory_entry de: fs::directory_iterator(p)) {
            fs::path canonical_path = fs::canonical(de);
            std::string name = canonical_path.generic_string();
            std::smatch res;
            std::regex_search(name, res, base_regex);
            if (res.empty()) continue;
            port_list.push_back(canonical_path.generic_string());
        }
    }
    catch (const fs::filesystem_error &ex) {}
#endif
	std::sort(port_list.begin(), port_list.end());
	return port_list;
}// end


#if defined (_WIN32) || defined( _WIN64)
namespace
{
	std::string to_utf8(const wchar_t* text)
	{
		const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
		if (size <= 1) return {};
		std::string result(static_cast<size_t>(size), '\0');
		WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], size, nullptr, nullptr);
		result.resize(static_cast<size_t>(size) - 1);
		return result;
	}

	/* The buffers below keep one character back, so a value without its terminating zero is still terminated */
	std::string registry_property(HDEVINFO devices, SP_DEVINFO_DATA& device, DWORD property)
	{
		wchar_t value[512] = {};
		if (!SetupDiGetDeviceRegistryPropertyW(devices, &device, property, nullptr, reinterpret_cast<BYTE*>(value),
			sizeof(value) - sizeof(wchar_t), nullptr)) return {};
		return to_utf8(value);
	}

	std::string port_name(HDEVINFO devices, SP_DEVINFO_DATA& device)
	{
		const HKEY key = SetupDiOpenDevRegKey(devices, &device, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
		if (key == INVALID_HANDLE_VALUE) return {};
		wchar_t value[256] = {};
		DWORD size = sizeof(value) - sizeof(wchar_t);
		DWORD type = 0;
		const LSTATUS status = RegQueryValueExW(key, L"PortName", nullptr, &type, reinterpret_cast<BYTE*>(value), &size);
		RegCloseKey(key);
		return status == ERROR_SUCCESS && type == REG_SZ ? to_utf8(value) : std::string();
	}

	std::string instance_id(DEVINST node)
	{
		wchar_t id[MAX_DEVICE_ID_LEN + 1] = {};
		return CM_Get_Device_IDW(node, id, MAX_DEVICE_ID_LEN, 0) == CR_SUCCESS ? to_utf8(id) : std::string();
	}

	/* The product string the device itself sent over the bus */
	std::string bus_description(DEVINST node)
	{
		wchar_t value[512] = {};
		ULONG size = sizeof(value) - sizeof(wchar_t);
		DEVPROPTYPE type = 0;
		if (CM_Get_DevNode_PropertyW(node, &DEVPKEY_Device_BusReportedDeviceDesc, &type, reinterpret_cast<BYTE*>(value), &size, 0) != CR_SUCCESS
			|| type != DEVPROP_TYPE_STRING) return {};
		return to_utf8(value);
	}

	/* The port can be a child of the USB device (an interface of a composite device, a bridge driver such as FTDI's), which alone
	   carries the serial number. Only a parent with the same vendor and product is that device: a Bluetooth port, say, must not
	   take over the identity of the USB adapter above it. */
	void identify_usb(DEVINST node, SerialPortInfo& info)
	{
		const auto ids = port_identification::usb_ids(info.hardware_id);
		if (!ids) return;
		info.vendor_id = ids->vendor;
		info.product_id = ids->product;
		for (int level = 0; level < 3; ++level)
		{
			const std::string id = instance_id(node);
			const auto node_ids = port_identification::usb_ids(id);
			if (!node_ids || node_ids->vendor != ids->vendor || node_ids->product != ids->product) return;
			if (port_identification::is_usb_device_node(id))
			{
				info.serial_number = port_identification::serial_number(id);
				info.product = bus_description(node);
				return;
			}
			if (CM_Get_Parent(&node, node, 0) != CR_SUCCESS) return;
		}
	}
}
#endif


std::vector<SerialPortInfo> GetComPortList::get_serial_port_info()
{
	std::vector<SerialPortInfo> result;
#if defined (_WIN32) || defined( _WIN64)
	const HDEVINFO devices = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_COMPORT, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
	if (devices == INVALID_HANDLE_VALUE) return result;
	SP_DEVINFO_DATA device = {};
	device.cbSize = sizeof(device);
	for (DWORD index = 0; SetupDiEnumDeviceInfo(devices, index, &device); ++index)
	{
		SerialPortInfo info;
		info.port = port_name(devices, device);
		if (info.port.empty()) continue;
		info.description = registry_property(devices, device, SPDRP_FRIENDLYNAME);
		info.manufacturer = registry_property(devices, device, SPDRP_MFG);
		info.hardware_id = instance_id(device.DevInst);
		identify_usb(device.DevInst, info);
		result.push_back(std::move(info));
	}
	SetupDiDestroyDeviceInfoList(devices);
#else
	for (const std::string& port : get_list_serial_ports())
	{
		SerialPortInfo info;
		info.port = port;
#if defined (__linux__)
		std::error_code error;
		const auto directory = std::filesystem::canonical(
			std::filesystem::path("/sys/class/tty") / std::filesystem::path(port).filename() / "device", error);
		if (!error)
		{
			const auto device = port_identification::read_sysfs(directory);
			info.hardware_id = directory.string();
			if (device.ids)
			{
				info.vendor_id = device.ids->vendor;
				info.product_id = device.ids->product;
			}
			info.serial_number = device.serial_number;
			info.manufacturer = device.manufacturer;
			info.product = device.product;
		}
#endif
		result.push_back(std::move(info));
	}
#endif
	std::sort(result.begin(), result.end(),
		[](const SerialPortInfo& a, const SerialPortInfo& b) { return port_identification::port_less(a.port, b.port); });
	return result;
}// end


void GetComPortList::print_serial_port_list()
{
	std::vector<std::string> lst = get_list_serial_ports();
	for (const std::string& s: lst)
	{
		std::cout << s << std::endl;
	}
} //  end
