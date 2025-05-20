PERIPHERALS = pwm pit spi
DRIVERS = pacer usb_serial nrf24 panic ledtape

SRC = racer.c

# Use low level of optimisation to simplify debugging
OPT = -O1

BOARD = racer

IR_RC5_DIR = $(DRIVER_DIR)/ir_rc5

VPATH += $(IR_RC5_DIR)
SRC += ir_rc5_rx.c

INCLUDES += -I$(IR_RC5_DIR)

include ../../boards/board.mk
