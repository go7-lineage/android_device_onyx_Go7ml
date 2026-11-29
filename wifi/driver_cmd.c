/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "includes.h"

#include "common.h"
#include "driver_nl80211.h"
#include "linux_ioctl.h"

int wpa_driver_nl80211_driver_cmd(void *priv, char *cmd, char *buf, size_t buf_len)
{
	struct i802_bss *bss = priv;
	u8 addr[ETH_ALEN];

	if (os_strncasecmp(cmd, "COUNTRY ", 8) == 0 && os_strlen(cmd + 8) == 2)
		return wpa_driver_nl80211_ops.set_country(priv, cmd + 8);
	if (os_strcasecmp(cmd, "MACADDR") == 0) {
		if (linux_get_ifhwaddr(bss->drv->global->ioctl_sock, bss->ifname, addr))
			return -1;
		return os_snprintf(buf, buf_len, "Macaddr = " MACSTR "\n", MAC2STR(addr));
	}
	return -1;
}

int wpa_driver_set_p2p_noa(void *priv, u8 count, int start, int duration)
{
	return 0;
}

int wpa_driver_get_p2p_noa(void *priv, u8 *buf, size_t len)
{
	return 0;
}

int wpa_driver_set_p2p_ps(void *priv, int legacy_ps, int opp_ps, int ctwindow)
{
	return -1;
}

int wpa_driver_set_ap_wps_p2p_ie(void *priv, const struct wpabuf *beacon,
				 const struct wpabuf *proberesp,
				 const struct wpabuf *assocresp)
{
	return 0;
}
