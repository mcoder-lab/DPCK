# SPDX-License-Identifier: Apache-2.0
# Vitis 2021.1 XSCT workspace & project builder for DPCK Zynq-7020 demo.
# Usage:
#   xsct create_vitis_workspace.tcl <workspace_dir> <xsa_file> <app_src_dir>

if { $argc < 3 } {
    puts "Usage: xsct create_vitis_workspace.tcl <workspace_dir> <xsa_file> <app_src_dir>"
    exit 1
}

set ws_dir      [file normalize [lindex $argv 0]]
set xsa_file    [file normalize [lindex $argv 1]]
set app_src_dir [file normalize [lindex $argv 2]]

set plat_name "dpck_zynq7020_plat"
set app_name  "dpck_zynq7020_demo"

puts "=== DPCK Vitis 2021.1 Builder ==="
puts "Workspace : $ws_dir"
puts "XSA       : $xsa_file"
puts "App Src   : $app_src_dir"

file mkdir $ws_dir
setws $ws_dir

platform create -name $plat_name -hw $xsa_file -proc ps7_cortexa9_0 -os standalone -out $ws_dir
platform active $plat_name
platform generate

app create -name $app_name -platform $plat_name -domain standalone_domain -template {Empty Application(C)}
importsources -name $app_name -path $app_src_dir

foreach cfg {debug release} {
    app config -name $app_name build-config $cfg
    app config -name $app_name -add include-path {${workspace_loc:/${ProjName}/src/dpck/include}}
    app config -name $app_name -add compiler-misc "-std=c99 -O2 -Wall"
    app config -name $app_name -add libraries "m"
}
app config -name $app_name build-config debug

app build -name $app_name

set elf_path "${ws_dir}/${app_name}/Debug/${app_name}.elf"
if { ![file exists $elf_path] } {
    puts "ERROR: Expected ELF not produced: $elf_path"
    exit 1
}
puts "SUCCESS: Built Vitis 2021.1 ELF -> $elf_path"
