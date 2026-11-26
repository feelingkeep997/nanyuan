idf_component_register(
    SRCS "LED/led.c" "KEY/KEY.c" "EXIT/exit.c" "UART/uart.c" "xl9555/xl9555.c" "IIC/iic.c" "BEEP/beep.c"
    INCLUDE_DIRS "." "LED" "KEY" "EXIT" "UART" "xl9555" "IIC" "BEEP"
    REQUIRES driver
)