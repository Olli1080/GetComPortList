#include <cstdio>
#include <iostream>
#include "GetComPortList.h"

int main()
{
	std::cout << "Print all serial port names:" << std::endl;
	GetComPortList::print_serial_port_list();
	std::cout << "Obtain a vector of port names:" << std::endl;
	std::vector<std::string> lst = GetComPortList::get_list_serial_ports();
	for (const std::string& s: lst)
	{
		std::cout << s << std::endl;
	}
	std::cout << "What the system knows about them:" << std::endl;
	for (const SerialPortInfo& info : GetComPortList::get_serial_port_info())
	{
		char usb[16] = "         ";
		if (info.vendor_id && info.product_id)
			std::snprintf(usb, sizeof(usb), "%04X:%04X", static_cast<unsigned>(*info.vendor_id), static_cast<unsigned>(*info.product_id));
		std::cout << info.port << "  " << usb << "  serial '" << info.serial_number << "'  product '" << info.product
			<< "'  manufacturer '" << info.manufacturer << "'  " << info.description << "  " << info.hardware_id << std::endl;
	}
	return 0;

} // end
