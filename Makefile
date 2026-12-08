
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

USEMODULE += gcoap
USEMODULE += sock_udp
USEMODULE += shell

include $(RIOTBASE)/Makefile.include