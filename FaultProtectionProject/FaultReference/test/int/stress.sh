#!/bin/bash
####
# stress.sh: repeat the FaultReference integration tests against fresh launches of the deployment
#
# Usage: stress.sh [iterations]   (run from FaultProtectionProject/FaultReference after `fprime-util build`)
#
# Each iteration launches the GDS and deployment four times: once for the non-destructive suite and once for each
# scenario that ends the process (reboot, preempt, fallback). Exits non-zero on the first failure; logs are kept in
# the directory named by STRESS_LOGS (default: ./logs/stress).
####
set -u
ITERATIONS="${1:-3}"
LOGS="${STRESS_LOGS:-${PWD}/logs/stress}"
CONFIG="${PWD}/test/int/int_config.json"
GDS_PID=""
mkdir -p "${LOGS}"

stop_gds() {
    if [ -n "${GDS_PID}" ]; then
        # The GDS runs in its own session: end it and the deployment it launched
        kill -- "-${GDS_PID}" 2> /dev/null
        wait "${GDS_PID}" 2> /dev/null
        GDS_PID=""
    fi
}
trap stop_gds EXIT

run() {
    local name="$1"
    local scenario="$2"
    local tests="$3"
    # A parameter file saved by an earlier run would change the tables this run starts with, and a stray file beside
    # the deployment binary makes the GDS refuse to select the application
    rm -f ../build-artifacts/*/FaultReference/bin/PrmDb.dat
    setsid fprime-gds --gui none > "${LOGS}/${name}.gds.log" 2>&1 &
    GDS_PID=$!
    sleep 10
    FP_FATAL_SCENARIO="${scenario}" pytest "${tests}" --deployment-config "${CONFIG}" -q > "${LOGS}/${name}.pytest.log" 2>&1
    local status=$?
    stop_gds
    echo "${name}: $(tail -n 1 "${LOGS}/${name}.pytest.log")"
    return "${status}"
}

for i in $(seq 1 "${ITERATIONS}"); do
    run "${i}-suite" none test/int/test_fault_protection.py || exit 1
    for scenario in reboot preempt fallback; do
        run "${i}-${scenario}" "${scenario}" test/int/test_fault_protection_fatal.py || exit 1
    done
done
echo "PASS: ${ITERATIONS} iterations"
