
# name of your application
APPLICATION = AIT-PR-03

# Change this to your board if you want to build for a different board
BOARD ?= native

# This has to be the absolute path to the RIOT base directory:
RIOTBASE ?= $(CURDIR)/RIOT-AIT-PR

# Comment this out to disable code in RIOT that does safety checking
# which is not needed in a production environment but helps in the
# development process:
DEVELHELP ?= 1

# Change this to 0 show compiler invocation lines by default:
QUIET ?= 1

SRC = main.c
SRC += application/gcoap_receiver.c
SRC += application/gcoap_sender.c
SRC += application/saul_receiver.c
SRC += application/cord_rd_discovery.c

USEMODULE += gcoap
USEMODULE += gnrc_sock_udp
USEMODULE += gnrc_ipv6_default
USEMODULE += od
USEMODULE += phydat
USEMODULE += saul_reg
USEMODULE += saul_default
USEMODULE += cord_ep_standalone
USEMODULE += shell
USEMODULE += shell_cmds_default
USEMODULE += uri_parser
USEMODULE += netdev_default
USEMODULE += auto_init_gnrc_netif

CFLAGS += "-DCONFIG_CORD_EP=\"AIT-PR-03\""
CFLAGS += "-DCONFIG_GCOAP_PDU_BUF_SIZE=512"

include $(RIOTBASE)/Makefile.include
