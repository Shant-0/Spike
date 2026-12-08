/*
 * ============================================================
 * File    : main.c
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Main entry point of the myOS operating system simulator.
 *
 * main.c is intentionally kept simple.
 *
 * It is responsible for:
 *
 *     1. Initializing the logger
 *     2. Booting the kernel
 *     3. Starting the interactive shell
 *     4. Shutting down the kernel
 *     5. Closing the logger
 *
 * All actual OS functionality belongs to the corresponding
 * subsystem modules.
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>

#include "config.h"
#include "logger.h"
#include "kernel.h"
#include "shell.h"


/* ============================================================
 * Main
 * ============================================================ */

int main(void)
{
    KernelContext *kernel;


    /*
     * --------------------------------------------------------
     * Step 1: Initialize Logger
     * --------------------------------------------------------
     *
     * The logger is initialized first because the kernel and
     * its subsystems may need to record boot events.
     */
    if (logger_init() != 0)
    {
        fprintf(
            stderr,
            "Spike: Failed to initialize logger.\n"
        );

        return EXIT_FAILURE;
    }


    log_info(
        "Spike simulator starting."
    );


    /*
     * --------------------------------------------------------
     * Step 2: Boot Kernel
     * --------------------------------------------------------
     *
     * kernel_boot() is responsible for creating and
     * initializing the OS subsystems.
     */
    kernel =
        kernel_boot();


    if (kernel == NULL)
    {
        log_error(
            "Kernel boot failed."
        );

        logger_close();

        return EXIT_FAILURE;
    }


    /*
     * --------------------------------------------------------
     * Step 3: Start Interactive Shell
     * --------------------------------------------------------
     *
     * The shell owns the interactive user session.
     *
     * The shell continues until the user enters:
     *
     *     exit
     *     quit
     *
     * or reaches EOF.
     */
    log_info(
        "Kernel boot successful. Starting shell."
    );


    shell_run(
        kernel
    );


    /*
     * --------------------------------------------------------
     * Step 4: Shutdown Kernel
     * --------------------------------------------------------
     *
     * Shutdown should happen after shell_run() returns.
     *
     * kernel_shutdown() is responsible for shutting down
     * the kernel subsystems in the correct dependency order.
     */
    log_info(
        "Shell terminated. Shutting down kernel."
    );


    kernel_shutdown(
        kernel
    );


    /*
     * --------------------------------------------------------
     * Step 5: Close Logger
     * --------------------------------------------------------
     *
     * The logger is closed last so that the shutdown process
     * can still write its final events.
     */
    log_info(
        "Spike simulator shutdown complete."
    );


    logger_close();


    return EXIT_SUCCESS;
}