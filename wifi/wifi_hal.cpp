/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "WifiHAL-go7ml"

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <new>
#include <string>

#include <cutils/properties.h>
#include <hardware_legacy/wifi_hal.h>
#include <linux/nl80211.h>
#include <log/log.h>
#include <netlink/genl/ctrl.h>
#include <netlink/genl/genl.h>

struct wifi_interface_info {
    char name[IFNAMSIZ];
};

struct wifi_info {
    int stop_fd = -1;
    wifi_cleaned_up_handler cleaned_up = nullptr;
    wifi_interface_info iface = {};
    wifi_interface_handle ifaces[1] = {};
};

static void get_iface_name(char* name) {
    char value[PROPERTY_VALUE_MAX];
    property_get("wifi.interface", value, "wlan0");
    strlcpy(name, value, IFNAMSIZ);
}

static bool iface_exists(const char* name) {
    struct stat st;
    return stat((std::string("/sys/class/net/") + name).c_str(), &st) == 0;
}

static wifi_error go7ml_wait_for_driver_ready() {
    char name[IFNAMSIZ];
    get_iface_name(name);
    for (int i = 0; i < 100; i++) {
        if (iface_exists(name)) return WIFI_SUCCESS;
        usleep(100 * 1000);
    }
    ALOGE("%s did not appear", name);
    return WIFI_ERROR_TIMED_OUT;
}

static wifi_error go7ml_initialize(wifi_handle* handle) {
    auto* info = new (std::nothrow) wifi_info;
    if (!info) return WIFI_ERROR_OUT_OF_MEMORY;
    get_iface_name(info->iface.name);
    info->stop_fd = eventfd(0, EFD_CLOEXEC);
    if (!iface_exists(info->iface.name) || info->stop_fd < 0) {
        ALOGE("initialize failed for %s: %s", info->iface.name, strerror(errno));
        if (info->stop_fd >= 0) close(info->stop_fd);
        delete info;
        return WIFI_ERROR_UNKNOWN;
    }
    info->ifaces[0] = &info->iface;
    *handle = info;
    return WIFI_SUCCESS;
}

static void go7ml_event_loop(wifi_handle handle) {
    uint64_t value;
    while (read(handle->stop_fd, &value, sizeof(value)) < 0 && errno == EINTR) {
    }
    handle->cleaned_up(handle);
    close(handle->stop_fd);
    delete handle;
}

static void go7ml_cleanup(wifi_handle handle, wifi_cleaned_up_handler handler) {
    handle->cleaned_up = handler;
    uint64_t one = 1;
    if (write(handle->stop_fd, &one, sizeof(one)) != sizeof(one)) {
        ALOGE("cannot stop the event loop: %s", strerror(errno));
    }
}

static wifi_error go7ml_get_ifaces(wifi_handle handle, int* num, wifi_interface_handle** ifaces) {
    *num = 1;
    *ifaces = handle->ifaces;
    return WIFI_SUCCESS;
}

static wifi_error go7ml_get_iface_name(wifi_interface_handle iface, char* name, size_t size) {
    if (strlcpy(name, iface->name, size) >= size) return WIFI_ERROR_INVALID_ARGS;
    return WIFI_SUCCESS;
}

static wifi_error go7ml_get_supported_feature_set(wifi_interface_handle, feature_set* set) {
    *set = 0;
    return WIFI_SUCCESS;
}

static wifi_error go7ml_set_country_code(wifi_interface_handle, const char* code) {
    if (!code || strlen(code) != 2) return WIFI_ERROR_INVALID_ARGS;
    char alpha2[3] = {static_cast<char>(toupper(code[0])), static_cast<char>(toupper(code[1])), 0};

    struct nl_sock* sock = nl_socket_alloc();
    if (!sock) return WIFI_ERROR_OUT_OF_MEMORY;
    struct nl_msg* msg = nullptr;
    int family = -1;
    int err = genl_connect(sock);
    if (!err) family = genl_ctrl_resolve(sock, "nl80211");
    if (family >= 0) msg = nlmsg_alloc();
    if (msg && genlmsg_put(msg, NL_AUTO_PORT, NL_AUTO_SEQ, family, 0, 0, NL80211_CMD_REQ_SET_REG, 0) &&
        !nla_put_string(msg, NL80211_ATTR_REG_ALPHA2, alpha2)) {
        err = nl_send_auto(sock, msg);
        if (err >= 0) err = nl_wait_for_ack(sock);
    } else {
        err = -1;
    }
    nlmsg_free(msg);
    nl_socket_free(sock);
    if (err < 0) {
        ALOGE("setting country %s failed: %d", alpha2, err);
        return WIFI_ERROR_UNKNOWN;
    }
    return WIFI_SUCCESS;
}

wifi_error init_wifi_vendor_hal_func_table(wifi_hal_fn* fn) {
    if (!fn) return WIFI_ERROR_INVALID_ARGS;
    fn->wifi_wait_for_driver_ready = go7ml_wait_for_driver_ready;
    fn->wifi_initialize = go7ml_initialize;
    fn->wifi_cleanup = go7ml_cleanup;
    fn->wifi_event_loop = go7ml_event_loop;
    fn->wifi_get_ifaces = go7ml_get_ifaces;
    fn->wifi_get_iface_name = go7ml_get_iface_name;
    fn->wifi_get_supported_feature_set = go7ml_get_supported_feature_set;
    fn->wifi_set_country_code = go7ml_set_country_code;
    return WIFI_SUCCESS;
}
