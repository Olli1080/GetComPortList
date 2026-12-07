#pragma  once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/* What the system knows about a serial port. Nothing is sent to the device: the ports are not opened. */
struct SerialPortInfo
{
	std::string port;                        /* as get_list_serial_ports() names it */
	std::optional<std::uint16_t> vendor_id;  /* USB only */
	std::optional<std::uint16_t> product_id; /* USB only */
	std::string serial_number;               /* of the USB device, empty when it has none */
	std::string manufacturer;                /* Windows: of the driver, Linux: of the device */
	std::string product;                     /* what the USB device calls itself */
	std::string description;                 /* Windows: the name in the device manager */
	std::string hardware_id;                 /* Windows: device instance ID, Linux: sysfs path */
};

class GetComPortList
{
public:
	GetComPortList();
	static std::vector<std::string> get_list_serial_ports();
	static void print_serial_port_list();
	/* Windows and Linux, on macOS only the port names are filled */
	static std::vector<SerialPortInfo> get_serial_port_info();
private:
}; // end


