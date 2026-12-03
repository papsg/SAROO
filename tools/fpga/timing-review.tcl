# Supplemental post-fit analysis; run in a COPY of a completed project.
# Preserve original SDC, fitted placement/routing and configuration products.
# No invented external delays or false-path exemptions are introduced.
package require ::quartus::project
project_open -revision SSMaster SSMaster
create_timing_netlist
read_sdc
file mkdir timing-review
set corner 0
foreach_in_collection condition [get_available_operating_conditions] {
    set_operating_conditions $condition
    derive_clock_uncertainty
    update_timing_netlist
    puts "SAROO_CORNER $corner model=[get_operating_conditions_info $condition -model] temperature=[get_operating_conditions_info $condition -temperature] voltage=[get_operating_conditions_info $condition -voltage]"
    foreach kind {setup hold recovery removal} {
        report_timing -$kind -npaths 10 -detail full_path \
            -file timing-review/corner${corner}-${kind}.rpt
    }
    incr corner
}
puts "SAROO_CORNERS_COMPLETE $corner"
delete_timing_netlist
project_close
