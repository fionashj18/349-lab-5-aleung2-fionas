#!/usr/bin/env python3

import time
import serial
import threading

import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation

MAX_LIST_LEN = 500

SERIAL_PORT = "/dev/cu.usbmodem21303"
BAUD = 115200


def main():

    # TODO: Open your serial port
    ser = serial.Serial(SERIAL_PORT, BAUD, timeout=1)

    input("Press Enter to start the motor test: ")
    ser.write(b"\r")
    ser.flush()

    data = [[], [], [], []]
    labels = ["left target", "left measured", "right target", "right measured"]

    # TODO: Read from serial
    while True:
        # waits for one line, then grabs any other lines waiting
        new_lines = [ser.readline()]
        while ser.in_waiting:
            new_lines.append(ser.readline())

        for raw in new_lines:
            # turns "40,38,40,41" into [40, 38, 40, 41]
            try:
                values = [int(v) for v in raw.decode().strip().split(",")]
            except ValueError: #not numbers
                continue
            if len(values) != 4: #wrong length of vaules
                continue
            # add each value to its list
            for d, v in zip(data, values):
                d.append(v)
                if len(d) > MAX_LIST_LEN:
                    d.pop(0)

    # TODO: Generate plots via matplotlib
        plt.cla() #clears old drawing
        for d, label in zip(data, labels):
            plt.plot(d, label=label)
        plt.legend(loc="upper right")
        plt.pause(0.01) #show new drawing

    return


if __name__ == "__main__":
    main()