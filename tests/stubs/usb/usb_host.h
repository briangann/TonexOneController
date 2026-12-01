#pragma once

/* Host stub of usb/usb_host.h: provides the handle types referenced by the
 * real usb_comms.h (class_driver_t) so the tested sources compile on the
 * host. The tested sources only read these fields via the boundary stubs, so
 * opaque pointer typedefs are sufficient. */

typedef void* usb_host_client_handle_t;
typedef void* usb_device_handle_t;