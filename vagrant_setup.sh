#!/bin/bash

# Detect if the script is sourced or executed
if [[ "${BASH_SOURCE[0]}" != "$0" ]]; then
    if [[ "$1" == "unset" ]]; then
        unset VAGRANT_BASE_FOLDER VAGRANT_HOME VAGRANT_DOTFILE_PATH
        return
    fi

    # Sourced: export variables, then re-execute as standalone
    export VAGRANT_BASE_FOLDER="/tmp/vagrant" # could also be "$HOME/sgoinfre/vagrant"
    export VAGRANT_HOME="$VAGRANT_BASE_FOLDER/.vagrant.d"
    export VAGRANT_DOTFILE_PATH="$VAGRANT_BASE_FOLDER/.vagrant"

    bash "$0" "$@"
    return
fi

set -e

# Colors
RESET="\033[0m"
BOLD="\033[1m"
RED="\033[0;31m"
GREEN="\033[0;32m"
YELLOW="\033[0;33m"
BLUE="\033[0;34m"
PURPLE="\033[0;35m"
CYAN="\033[0;36m"
WHITE="\033[0;37m"

_echo_stderr() {
    echo "$@" >&2
}

_show_help() {
    echo -e "${BOLD}Usage:${RESET} $0 [command]"
    echo
    echo -e "${BOLD}Commands:${RESET}"
    echo -e "  ${CYAN}help, h, ?${RESET}       Show this help message"
    echo -e "  (no command)     Create, start and SSH into the vagrant machine"
    echo
    echo -e "  ${CYAN}info${RESET}             Outputs info about the vagrant machine"
    echo -e "  ${CYAN}up, start${RESET}        Create and start the vagrant machine"
    echo -e "  ${CYAN}ssh${RESET}              SSH into the running vagrant machine"
    echo -e "  ${CYAN}status${RESET}           Outputs status of the vagrant machine"
    echo -e "  ${CYAN}halt, stop${RESET}       Stop the vagrant machine"
    echo -e "  ${CYAN}destroy, delete${RESET}  Destroy the vagrant machine"
    echo -e "  ${CYAN}suspend${RESET}          Suspend the running vagrant machine"
    echo -e "  ${CYAN}resume${RESET}           Resume a suspended vagrant machine"
    echo -e "  ${CYAN}reload${RESET}           Restart and provision the vagrant machine"
    echo -e "  ${CYAN}provision${RESET}        Run provisioning scripts on the vagrant machine"
    echo
    echo -e "  ${CYAN}unset${RESET}            Unset the environment variables created by the script"
    echo
}

# only a single command is allowed
if (( $# > 1 )); then
  _echo_stderr -e "${RED}${BOLD}$0${RED}: Error:${RESET} only one command may be passed.\n" >&2
  _show_help
  exit 1
elif [[ "$1" == "unset" ]]; then
    if [[ -n "$VAGRANT_BASE_FOLDER" || -n "$VAGRANT_HOME" || -n "$VAGRANT_DOTFILE_PATH" ]]; then
        _echo_stderr -e "${RED}${BOLD}$0${RED}: Error:${RESET} The script must be sourced to unset environment variables."
        _echo_stderr -e "Use '${GREEN}${BOLD}. $0 unset${RESET}' or '${GREEN}${BOLD}source $0 unset${RESET}' to setup them automatically"
    fi
    exit 1
elif [[ "$1" == "h" || "$1" == "help" || "$1" == "?" ]]; then
    _show_help
    exit 0
fi

# Check if Vagrantfile exists
if [[ ! -f Vagrantfile ]]; then
    _echo_stderr -e "${RED}${BOLD}$0${RED}: Error:${RESET} Vagrantfile not found in the current directory."
    exit 1
fi

# Check required variables
if [[ -z "$VAGRANT_BASE_FOLDER" || -z "$VAGRANT_HOME" || -z "$VAGRANT_DOTFILE_PATH" ]]; then
    _echo_stderr -e "${RED}${BOLD}$0${RED}: Error:${RESET} VAGRANT_BASE_FOLDER, VAGRANT_HOME, and VAGRANT_DOTFILE_PATH must be defined."
    _echo_stderr -e "Use '${GREEN}${BOLD}. $0${RESET}' or '${GREEN}${BOLD}source $0${RESET}' to setup them automatically"
    exit 1
fi

# Set the VM name dynamically from Vagrantfile
VM_NAME=$(ruby -ne '
  found = false
  if /config\.vm\.define\s+([a-zA-Z_][a-zA-Z0-9_]*)/ =~ $_
    var = $1
    if File.read("Vagrantfile") =~ /#{var}\s*=\s*[\"\x27]([^\"\x27]+)[\"\x27]/
      puts $1; found = true; exit
    end
  elsif /config\.vm\.define\s+[\"\x27]([^\"\x27]+)[\"\x27]/ =~ $_
    puts $1; found = true; exit
  end
  END { puts "default" unless found }
' Vagrantfile)

_confirm() {
  read -p "$1 [y/N]: " ans
  case $ans in
    [Yy]*) return 0 ;;
    *) return 1 ;;
  esac
}

_vm_info() {
  # Determine the current state of the VM
  local state
  state=$(vagrant status "$VM_NAME" --machine-readable | awk -F, '$3=="state" {print $4; exit}')

  # If it's not "running", show error and abort
  if [[ "$state" != "running" ]]; then
    _echo_stderr -e "${RED}${BOLD}$0${RED}: Error:${RESET} VM '${YELLOW}${VM_NAME}${RESET}' is not running (state: ${YELLOW}${state}${RESET})."
    _echo_stderr -e "${RED}Use '${BOLD}$0 up${RED}' to start it.${RESET}"
    return 1
  fi

  # If we got here, the VM is running, show its IP and port forwards
  local ip
  ip=$(vagrant ssh -c "hostname -I" 2>/dev/null | tr -d '\r')

  echo -e "${BOLD}VM IP:${RESET} ${ip:-<unavailable>}"
  echo -e "${BOLD}Port Forwarding:${RESET}"
  vagrant port --machine-readable | awk -F, '$3=="forwarded_port" { printf "  %s → localhost:%s\n", $4, $5 }'
}

_vagrant_up() {
    # Get the default machine folder from VBox
    local default_folder=$(VBoxManage list systemproperties | grep "Default machine folder" | cut -d ':' -f2 | xargs)

    if [ -z "${default_folder}" ]; then
        _echo_stderr -e "${RED}${BOLD}$0${RED}: Error:${RESET} VBox Default machine folder is empty, something must be wrong"
        return 1
    else
        echo -e "${BLUE}VBox Default machine folder: ${GREEN}'${BOLD}${default_folder}${GREEN}'${RESET}"
    fi

    # Restore the default machine folder of VBox
    _restore_default_machine_folder() {
        echo -e "${PURPLE}Reverting VirtualBox machine folder to: '${BOLD}${default_folder}${PURPLE}'${RESET}"
        VBoxManage setproperty machinefolder "${default_folder}"
        echo -e "${PURPLE}Machine folder reverted.${RESET}"
    }

    _cleanup_error() {
        _echo_stderr -e "${RED}${BOLD}$0${RED}: An error occured.${RESET}"
        _restore_default_machine_folder
        exit 1
    }

    # Trap INT (Ctrl-C), and ERR to run _cleanup_error
    trap _cleanup_error INT ERR

    echo -e "${PURPLE}Setting VirtualBox machine folder to: '${BOLD}${VAGRANT_BASE_FOLDER}${PURPLE}'${RESET}"
    VBoxManage setproperty machinefolder "${VAGRANT_BASE_FOLDER}"

    echo -e "${PURPLE}Launching Vagrant VM: '${BOLD}${VM_NAME}${PURPLE}'${RESET}"
    vagrant up

    # Remove trap INT (Ctrl-C), and ERR
    trap - INT ERR

    _restore_default_machine_folder

    echo -e "${GREEN}VM creation complete.${RESET}"
}

_vagrant_ssh() { vagrant ssh "$VM_NAME"; }
_vagrant_status() { vagrant status "$VM_NAME"; }
_vagrant_halt() { vagrant halt "$VM_NAME"; }

_vagrant_destroy() {
  if _confirm "Destroy VM '$VM_NAME'?"; then
    vagrant destroy -fg "$VM_NAME"
  else
    echo "Aborted."
  fi
}

_vagrant_suspend() { vagrant suspend "$VM_NAME"; }
_vagrant_resume() { vagrant resume "$VM_NAME"; }
_vagrant_reload() { vagrant reload --provision "$VM_NAME"; }
_vagrant_provision() { vagrant provision "$VM_NAME"; }

# dispatch $1 (or default)
case "${1:-}" in
  "")         _vagrant_up; _vagrant_ssh ;; # default
  up|start)   _vagrant_up; _vm_info;;
  info)       _vm_info             ;;
  ssh)        _vagrant_ssh         ;;
  status)     _vagrant_status      ;;
  halt|stop)  _vagrant_halt        ;;
  destroy|delete) _vagrant_destroy ;;
  suspend)    _vagrant_suspend     ;;
  resume)     _vagrant_resume      ;;
  reload)     _vagrant_reload      ;;
  provision)  _vagrant_provision   ;;
  *)
    _echo_stderr -e "${RED}${BOLD}$0${RED}: Unknown command:${RESET} $1\n"
    _show_help
    exit 1
    ;;
esac

exit 0
