# GetComPortList

A simple C++ class for enumerating COM ports on a computer.  Useful
for embedded programming or for communication with USB-to-serial
bridge devices.

![Example Windows Run](./images/example-win.jpeg)

![Example Max OS X Run](./images/example-mac.jpeg)

![Example Linux Run](./images/example-linux.jpeg)


## Motivation

This C++ class provides cross-platform enumeration of serial ports
for `Windows`, `Linux` and `Mac OS X`.

## Getting Started

Uses the `C++17` standard library.


### Example Usage

Please see the `main.cpp` file for further details.  A complete
sample program is provided below.

```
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
	return 0;

} // end
```


### Identifying the devices

`GetComPortList::get_serial_port_info()` returns per port what the system knows about it: USB vendor and product ID,
serial number, the product string of the device, manufacturer and (Windows) the name in the device manager. The ports are
not opened and nothing is sent to the devices.

```
for (const SerialPortInfo& info : GetComPortList::get_serial_port_info())
{
	if (info.vendor_id == 0x0403 && info.product_id == 0x6001) std::cout << info.port << " " << info.serial_number << std::endl;
}
```

Windows and Linux. On macOS only the port names are filled. Link `setupapi`, `cfgmgr32` and `advapi32` on Windows (the
CMake target and MSVC do it by themselves) and compile `PortIdentification.cpp` along with `GetComPortList.cpp`.

### Tests and fuzzing

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
powershell -File fuzz\run.ps1 -Seconds 600
```


### Documentation

This readme file and C++ class should be easily understandable. Please feel free to contact me
if you would like to have changes made to the code.


## Authors

* **Nicholas J. Kinar**
* Contributors to the repo
