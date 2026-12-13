from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def test_network_probe_policy_enforces_ppp_gate_https_and_success_status(tmp_path):
    compiler = shutil.which("cc")
    assert compiler, "A C compiler is required for the host policy test"

    component = ROOT / "components" / "network_probe" / "network_probe_policy.c"
    harness = Path(__file__).with_name("network_probe_policy_test.c")
    binary = tmp_path / "network_probe_policy_test"

    command = [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", str(harness)]
    if component.exists():
        command.append(str(component))
    command.extend(["-o", str(binary)])

    compiled = subprocess.run(command, capture_output=True, text=True, check=False)
    assert compiled.returncode == 0, compiled.stdout + compiled.stderr

    result = subprocess.run([str(binary)], capture_output=True, text=True, check=False)
    assert result.returncode == 0, result.stdout + result.stderr
