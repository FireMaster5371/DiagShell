#ifndef SHELL_COMMANDS_H
#define SHELL_COMMANDS_H

/* Runs one command line typed at the prompt.
 * Returns 1 when the shell must stop (command "exit"), 0 otherwise.
 * Reboot does not return. */
int shell_execute_command(const char *cmd);

#endif
