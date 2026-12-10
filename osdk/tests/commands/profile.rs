// SPDX-License-Identifier: MPL-2.0

use std::{ffi::OsStr, fs, os::unix::ffi::OsStrExt, path::Path};

use serde_json::{Value, json};

use crate::util::{assert_success, cargo_osdk};

const PROFILE: &str = r#"{"stack_traces":[{"0":["idle"],"1":["worker"]}]}"#;

fn write_profile_fixture(path: &Path) {
    fs::create_dir(path.join("src")).unwrap();
    fs::write(
        path.join("Cargo.toml"),
        "[package]\nname = \"profile-test\"\nversion = \"0.1.0\"\n",
    )
    .unwrap();
    fs::write(path.join("src/lib.rs"), "").unwrap();
    fs::write(path.join("OSDK.toml"), "").unwrap();
    fs::write(path.join("trace.json"), PROFILE).unwrap();
}

#[test]
fn export_filtered_json_profile() {
    let dir = tempfile::tempdir().unwrap();
    write_profile_fixture(dir.path());
    let destination = dir.path().join("filtered.json");
    fs::write(&destination, "x".repeat(PROFILE.len() * 2)).unwrap();
    let output = cargo_osdk([
        "profile",
        "--parse",
        "trace.json",
        "--cpu-mask",
        "2",
        "--output",
        "filtered.json",
    ])
    .current_dir(dir.path())
    .output()
    .unwrap();

    assert_success(&output);
    let filtered: Value = serde_json::from_slice(&fs::read(destination).unwrap()).unwrap();
    assert_eq!(filtered, json!({"stack_traces": [{"1": ["worker"]}]}));
    assert_eq!(
        fs::read_to_string(dir.path().join("trace.json")).unwrap(),
        PROFILE
    );
}

#[cfg(target_os = "linux")]
#[test]
fn report_profile_write_errors() {
    let dir = tempfile::tempdir().unwrap();
    write_profile_fixture(dir.path());
    let output = cargo_osdk([
        "profile",
        "--parse",
        "trace.json",
        "--format",
        "json",
        "--output",
        "/dev/full",
    ])
    .current_dir(dir.path())
    .output()
    .unwrap();

    assert!(!output.status.success());
    assert!(
        String::from_utf8_lossy(&output.stderr)
            .contains("failed to write profile output /dev/full")
    );
}

#[test]
fn reject_profile_output_aliasing_input() {
    let dir = tempfile::tempdir().unwrap();
    write_profile_fixture(dir.path());
    let input = dir.path().join("trace.json");
    fs::hard_link(&input, dir.path().join("alias.json")).unwrap();

    for output_args in [
        ["--output", "trace.json"],
        ["--output", "alias.json"],
        ["--format", "json"],
    ] {
        let output = cargo_osdk([
            "profile",
            "--parse",
            "trace.json",
            output_args[0],
            output_args[1],
        ])
        .current_dir(dir.path())
        .output()
        .unwrap();

        assert!(!output.status.success());
        assert!(String::from_utf8_lossy(&output.stderr).contains("input profile"));
        assert_eq!(fs::read_to_string(&input).unwrap(), PROFILE);
    }
}

#[test]
fn preserve_non_utf8_input_path() {
    let dir = tempfile::tempdir().unwrap();
    write_profile_fixture(dir.path());
    let input_name = OsStr::from_bytes(b"trace-\xff.json");
    let input = dir.path().join(input_name);
    let other = dir.path().join("trace-\u{fffd}.json");
    fs::rename(dir.path().join("trace.json"), &input).unwrap();
    fs::write(&other, "keep this file").unwrap();

    let output = cargo_osdk([
        OsStr::new("profile"),
        OsStr::new("--parse"),
        input_name,
        OsStr::new("--format"),
        OsStr::new("json"),
    ])
    .current_dir(dir.path())
    .output()
    .unwrap();

    assert!(!output.status.success());
    assert!(String::from_utf8_lossy(&output.stderr).contains("input profile"));
    assert_eq!(fs::read_to_string(input).unwrap(), PROFILE);
    assert_eq!(fs::read_to_string(other).unwrap(), "keep this file");
}
