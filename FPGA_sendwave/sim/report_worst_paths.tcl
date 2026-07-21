package require ::quartus::project

project_open DAC904_HighSpeedDAC
create_timing_netlist
read_sdc
update_timing_netlist
report_timing -setup -npaths 10 -detail full_path
delete_timing_netlist
project_close
