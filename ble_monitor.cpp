#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <thread>
#include <chrono>
#include <csignal>
#include <atomic>
#include <gio/gio.h>

// Target UUIDs
const char* TARGET_SERVICE_UUID = "de8a5aac-a99b-c315-0c80-60d4cbb51224";
const char* TARGET_CHAR_UUID = "61a885a4-41c3-60d0-9a53-6d652a70d29c";

std::atomic<bool> running(true);

void signal_handler(int signal) {
    running = false;
}

class BLEMonitor {
private:
    GDBusConnection* connection;
    GMainLoop* loop;
    std::string adapter_path;
    std::string device_path;
    std::string char_path;
    
public:
    BLEMonitor() : connection(nullptr), loop(nullptr) {}
    
    ~BLEMonitor() {
        if (connection) {
            g_object_unref(connection);
        }
        if (loop) {
            g_main_loop_unref(loop);
        }
    }
    
    bool initialize() {
        GError* error = nullptr;
        connection = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &error);
        if (error) {
            std::cerr << "Failed to connect to D-Bus: " << error->message << std::endl;
            g_error_free(error);
            return false;
        }
        
        loop = g_main_loop_new(nullptr, FALSE);
        adapter_path = "/org/bluez/hci0";
        
        return true;
    }
    
    bool set_adapter_property(const std::string& property, GVariant* value) {
        GError* error = nullptr;
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            adapter_path.c_str(),
            "org.freedesktop.DBus.Properties",
            "Set",
            g_variant_new("(ssv)", "org.bluez.Adapter1", property.c_str(), value),
            nullptr,
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            std::cerr << "Failed to set " << property << ": " << error->message << std::endl;
            g_error_free(error);
            return false;
        }
        
        if (result) {
            g_variant_unref(result);
        }
        
        return true;
    }
    
    bool get_adapter_powered() {
        GError* error = nullptr;
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            adapter_path.c_str(),
            "org.freedesktop.DBus.Properties",
            "Get",
            g_variant_new("(ss)", "org.bluez.Adapter1", "Powered"),
            G_VARIANT_TYPE("(v)"),
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            g_error_free(error);
            return false;
        }
        
        GVariant* value;
        g_variant_get(result, "(v)", &value);
        gboolean powered = g_variant_get_boolean(value);
        
        g_variant_unref(value);
        g_variant_unref(result);
        
        return powered;
    }
    
    bool power_on_adapter() {
        if (get_adapter_powered()) {
            std::cout << "Adapter already powered on" << std::endl;
            return true;
        }
        
        std::cout << "Powering on Bluetooth adapter..." << std::endl;
        if (!set_adapter_property("Powered", g_variant_new_boolean(TRUE))) {
            return false;
        }
        
        // Wait a moment for adapter to power on
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        
        if (!get_adapter_powered()) {
            std::cerr << "Failed to power on adapter" << std::endl;
            return false;
        }
        
        std::cout << "Adapter powered on successfully" << std::endl;
        return true;
    }
    
    bool start_scan() {
        // First ensure adapter is powered on
        if (!power_on_adapter()) {
            return false;
        }
        
        GError* error = nullptr;
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            adapter_path.c_str(),
            "org.bluez.Adapter1",
            "StartDiscovery",
            nullptr,
            nullptr,
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            std::cerr << "Failed to start scan: " << error->message << std::endl;
            g_error_free(error);
            return false;
        }
        
        if (result) {
            g_variant_unref(result);
        }
        
        std::cout << "Scanning for BLE devices..." << std::endl;
        return true;
    }
    
    bool stop_scan() {
        GError* error = nullptr;
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            adapter_path.c_str(),
            "org.bluez.Adapter1",
            "StopDiscovery",
            nullptr,
            nullptr,
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            g_error_free(error);
            return false;
        }
        
        if (result) {
            g_variant_unref(result);
        }
        
        return true;
    }
    
    std::vector<std::string> get_devices() {
        std::vector<std::string> devices;
        GError* error = nullptr;
        
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            "/",
            "org.freedesktop.DBus.ObjectManager",
            "GetManagedObjects",
            nullptr,
            G_VARIANT_TYPE("(a{oa{sa{sv}}})"),
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            std::cerr << "Failed to get managed objects: " << error->message << std::endl;
            g_error_free(error);
            return devices;
        }
        
        GVariantIter* iter;
        const gchar* object_path;
        GVariant* interfaces;
        
        g_variant_get(result, "(a{oa{sa{sv}}})", &iter);
        
        while (g_variant_iter_loop(iter, "{&o@a{sa{sv}}}", &object_path, &interfaces)) {
            std::string path(object_path);
            if (path.find("/org/bluez/hci0/dev_") == 0) {
                devices.push_back(path);
            }
        }
        
        g_variant_iter_free(iter);
        g_variant_unref(result);
        
        return devices;
    }
    
    std::string get_property_string(const std::string& object_path, const std::string& interface, const std::string& property) {
        GError* error = nullptr;
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            object_path.c_str(),
            "org.freedesktop.DBus.Properties",
            "Get",
            g_variant_new("(ss)", interface.c_str(), property.c_str()),
            G_VARIANT_TYPE("(v)"),
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            g_error_free(error);
            return "";
        }
        
        GVariant* value;
        g_variant_get(result, "(v)", &value);
        
        const gchar* str_value = g_variant_get_string(value, nullptr);
        std::string ret(str_value ? str_value : "");
        
        g_variant_unref(value);
        g_variant_unref(result);
        
        return ret;
    }
    
    std::vector<std::string> get_property_string_array(const std::string& object_path, const std::string& interface, const std::string& property) {
        std::vector<std::string> result_vec;
        GError* error = nullptr;
        
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            object_path.c_str(),
            "org.freedesktop.DBus.Properties",
            "Get",
            g_variant_new("(ss)", interface.c_str(), property.c_str()),
            G_VARIANT_TYPE("(v)"),
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            g_error_free(error);
            return result_vec;
        }
        
        GVariant* value;
        g_variant_get(result, "(v)", &value);
        
        GVariantIter* iter;
        const gchar* uuid;
        g_variant_get(value, "as", &iter);
        
        while (g_variant_iter_loop(iter, "&s", &uuid)) {
            result_vec.push_back(uuid);
        }
        
        g_variant_iter_free(iter);
        g_variant_unref(value);
        g_variant_unref(result);
        
        return result_vec;
    }
    
    bool connect_device(const std::string& device_path) {
        std::cout << "Connecting to device..." << std::endl;
        GError* error = nullptr;
        
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            device_path.c_str(),
            "org.bluez.Device1",
            "Connect",
            nullptr,
            nullptr,
            G_DBUS_CALL_FLAGS_NONE,
            30000,  // 30 second timeout
            nullptr,
            &error
        );
        
        if (error) {
            std::cerr << "Failed to connect: " << error->message << std::endl;
            g_error_free(error);
            return false;
        }
        
        if (result) {
            g_variant_unref(result);
        }
        
        std::cout << "Connected successfully!" << std::endl;
        return true;
    }
    
    std::string find_characteristic(const std::string& service_uuid, const std::string& char_uuid) {
        auto devices = get_devices();
        
        for (const auto& device_path : devices) {
            GError* error = nullptr;
            GVariant* result = g_dbus_connection_call_sync(
                connection,
                "org.bluez",
                "/",
                "org.freedesktop.DBus.ObjectManager",
                "GetManagedObjects",
                nullptr,
                G_VARIANT_TYPE("(a{oa{sa{sv}}})"),
                G_DBUS_CALL_FLAGS_NONE,
                -1,
                nullptr,
                &error
            );
            
            if (error) {
                g_error_free(error);
                continue;
            }
            
            GVariantIter* iter;
            const gchar* object_path;
            GVariant* interfaces;
            
            g_variant_get(result, "(a{oa{sa{sv}}})", &iter);
            
            while (g_variant_iter_loop(iter, "{&o@a{sa{sv}}}", &object_path, &interfaces)) {
                std::string path(object_path);
                
                if (path.find(device_path) == 0 && path.find("/service") != std::string::npos) {
                    std::string uuid = get_property_string(path, "org.bluez.GattService1", "UUID");
                    
                    if (uuid == service_uuid) {
                        // Found the service, now look for characteristic
                        GVariantIter* iter2;
                        const gchar* char_path;
                        GVariant* char_interfaces;
                        
                        g_variant_get(result, "(a{oa{sa{sv}}})", &iter2);
                        
                        while (g_variant_iter_loop(iter2, "{&o@a{sa{sv}}}", &char_path, &char_interfaces)) {
                            std::string cpath(char_path);
                            
                            if (cpath.find(path) == 0 && cpath.find("/char") != std::string::npos) {
                                std::string cuuid = get_property_string(cpath, "org.bluez.GattCharacteristic1", "UUID");
                                
                                if (cuuid == char_uuid) {
                                    g_variant_iter_free(iter2);
                                    g_variant_iter_free(iter);
                                    g_variant_unref(result);
                                    return cpath;
                                }
                            }
                        }
                        
                        g_variant_iter_free(iter2);
                    }
                }
            }
            
            g_variant_iter_free(iter);
            g_variant_unref(result);
        }
        
        return "";
    }
    
    bool start_notify(const std::string& char_path) {
        std::cout << "Enabling notifications on characteristic..." << std::endl;
        GError* error = nullptr;
        
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            char_path.c_str(),
            "org.bluez.GattCharacteristic1",
            "StartNotify",
            nullptr,
            nullptr,
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            std::cerr << "Failed to start notifications: " << error->message << std::endl;
            g_error_free(error);
            return false;
        }
        
        if (result) {
            g_variant_unref(result);
        }
        
        std::cout << "Notifications enabled!" << std::endl;
        return true;
    }
    
    static void properties_changed_callback(GDBusConnection* connection,
                                           const gchar* sender_name,
                                           const gchar* object_path,
                                           const gchar* interface_name,
                                           const gchar* signal_name,
                                           GVariant* parameters,
                                           gpointer user_data) {
        BLEMonitor* monitor = static_cast<BLEMonitor*>(user_data);
        
        if (std::string(object_path) == monitor->char_path) {
            const gchar* iface;
            GVariant* changed_properties;
            GVariant* invalidated_properties;
            
            g_variant_get(parameters, "(&s@a{sv}@as)", &iface, &changed_properties, &invalidated_properties);
            
            GVariantIter* iter;
            const gchar* key;
            GVariant* value;
            
            g_variant_get(changed_properties, "a{sv}", &iter);
            
            while (g_variant_iter_loop(iter, "{&sv}", &key, &value)) {
                if (std::string(key) == "Value") {
                    GVariantIter* value_iter;
                    guchar byte;
                    
                    g_variant_get(value, "ay", &value_iter);
                    
                    std::cout << "Characteristic value changed: ";
                    while (g_variant_iter_loop(value_iter, "y", &byte)) {
                        printf("%02x ", byte);
                    }
                    std::cout << std::endl;
                    
                    g_variant_iter_free(value_iter);
                }
            }
            
            g_variant_iter_free(iter);
            g_variant_unref(changed_properties);
            g_variant_unref(invalidated_properties);
        }
    }
    
    void run() {
        if (!initialize()) {
            return;
        }
        
        // Check if bluetoothd is running
        GError* error = nullptr;
        GVariant* result = g_dbus_connection_call_sync(
            connection,
            "org.bluez",
            "/",
            "org.freedesktop.DBus.ObjectManager",
            "GetManagedObjects",
            nullptr,
            G_VARIANT_TYPE("(a{oa{sa{sv}}})"),
            G_DBUS_CALL_FLAGS_NONE,
            -1,
            nullptr,
            &error
        );
        
        if (error) {
            std::cerr << "BlueZ service not available. Make sure bluetooth service is running:" << std::endl;
            std::cerr << "  sudo systemctl start bluetooth" << std::endl;
            g_error_free(error);
            return;
        }
        
        if (result) {
            g_variant_unref(result);
        }
        
        if (!start_scan()) {
            std::cerr << "\nTroubleshooting tips:" << std::endl;
            std::cerr << "  1. Ensure Bluetooth service is running: sudo systemctl start bluetooth" << std::endl;
            std::cerr << "  2. Check adapter exists: hciconfig" << std::endl;
            std::cerr << "  3. Unblock Bluetooth if needed: sudo rfkill unblock bluetooth" << std::endl;
            return;
        }
        
        std::cout << "Searching for device with service UUID: " << TARGET_SERVICE_UUID << std::endl;
        
        // Scan for a longer period and check for devices more thoroughly
        bool found = false;
        for (int i = 0; i < 40 && !found && running; i++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            
            auto devices = get_devices();
            for (const auto& dev_path : devices) {
                // Try to get UUIDs
                auto uuids = get_property_string_array(dev_path, "org.bluez.Device1", "UUIDs");
                
                // Also check if device is already connected with our service
                for (const auto& uuid : uuids) {
                    if (uuid == TARGET_SERVICE_UUID) {
                        std::string name = get_property_string(dev_path, "org.bluez.Device1", "Name");
                        std::string addr = get_property_string(dev_path, "org.bluez.Device1", "Address");
                        std::cout << "Found target device: " << dev_path << std::endl;
                        if (!name.empty()) std::cout << "  Name: " << name << std::endl;
                        if (!addr.empty()) std::cout << "  Address: " << addr << std::endl;
                        device_path = dev_path;
                        found = true;
                        break;
                    }
                }
                
                if (found) break;
            }
            
            if (i % 4 == 0 && i > 0) {
                std::cout << "Still scanning... (" << devices.size() << " devices found)" << std::endl;
            }
        }
        
        stop_scan();
        
        if (!found) {
            std::cerr << "\nDevice not found!" << std::endl;
            std::cerr << "Make sure your BLE device is:" << std::endl;
            std::cerr << "  - Powered on and advertising" << std::endl;
            std::cerr << "  - Within range" << std::endl;
            std::cerr << "  - Broadcasting the service UUID: " << TARGET_SERVICE_UUID << std::endl;
            return;
        }
        
        if (!connect_device(device_path)) {
            return;
        }
        
        // Wait longer for services to be resolved on Debian
        std::cout << "Waiting for services to be discovered..." << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(3));
        
        char_path = find_characteristic(TARGET_SERVICE_UUID, TARGET_CHAR_UUID);
        
        if (char_path.empty()) {
            std::cerr << "Characteristic not found!" << std::endl;
            std::cerr << "Trying to wait longer for service resolution..." << std::endl;
            std::this_thread::sleep_for(std::chrono::seconds(2));
            char_path = find_characteristic(TARGET_SERVICE_UUID, TARGET_CHAR_UUID);
            
            if (char_path.empty()) {
                std::cerr << "Still not found. The device may not expose this characteristic." << std::endl;
                return;
            }
        }
        
        std::cout << "Found characteristic: " << char_path << std::endl;
        
        // Subscribe to property changes
        g_dbus_connection_signal_subscribe(
            connection,
            "org.bluez",
            "org.freedesktop.DBus.Properties",
            "PropertiesChanged",
            char_path.c_str(),
            nullptr,
            G_DBUS_SIGNAL_FLAGS_NONE,
            properties_changed_callback,
            this,
            nullptr
        );
        
        if (!start_notify(char_path)) {
            return;
        }
        
        std::cout << "Monitoring notifications (Ctrl+C to stop)..." << std::endl;
        
        // Run main loop
        while (running) {
            g_main_context_iteration(g_main_loop_get_context(loop), FALSE);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        std::cout << "\nShutting down..." << std::endl;
    }
};

int main() {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    BLEMonitor monitor;
    monitor.run();
    
    return 0;
}
