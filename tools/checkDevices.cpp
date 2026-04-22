#include <CL/cl.h>
#include <iostream>
#include <vector>

int main(void)
{
    cl_uint numPlatforms;
    clGetPlatformIDs(0, nullptr, &numPlatforms);
    std::vector<cl_platform_id> platforms(numPlatforms);
    clGetPlatformIDs(numPlatforms, platforms.data(), nullptr);

    for (auto platform : platforms) {
        char name[128];
        clGetPlatformInfo(platform, CL_PLATFORM_NAME, sizeof(name), name, nullptr);
        std::cout << "Platform: " << name << std::endl;

        cl_uint numDevices;
        clGetDeviceIDs(platform, CL_DEVICE_TYPE_ALL, 0, nullptr, &numDevices);
        std::vector<cl_device_id> devices(numDevices);
        clGetDeviceIDs(platform, CL_DEVICE_TYPE_ALL, numDevices, devices.data(), nullptr);

        for (auto device : devices) {
            char deviceName[128];
            cl_device_type type;
            clGetDeviceInfo(device, CL_DEVICE_NAME, sizeof(deviceName), deviceName, nullptr);
            clGetDeviceInfo(device, CL_DEVICE_TYPE, sizeof(type), &type, nullptr);

            std::cout << "  Device: " << deviceName << " [";
            if (type & CL_DEVICE_TYPE_CPU) std::cout << "CPU";
            else if (type & CL_DEVICE_TYPE_GPU) std::cout << "GPU";
            else if (type & CL_DEVICE_TYPE_ACCELERATOR) std::cout << "Accelerator";
            else std::cout << "Other";
            std::cout << "]" << std::endl;
        }
    }
}
