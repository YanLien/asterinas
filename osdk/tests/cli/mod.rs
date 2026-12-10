// SPDX-License-Identifier: MPL-2.0

use std::fs;

use crate::util::*;

#[test]
fn cli_help_message() {
    let output = cargo_osdk(["-h"]).output().unwrap();
    assert_success(&output);
    assert_stdout_contains_msg(&output, "cargo osdk <COMMAND>");
}

#[test]
fn cli_new_help_message() {
    let output = cargo_osdk(["new", "-h"]).output().unwrap();
    assert_success(&output);
    assert_stdout_contains_msg(&output, "cargo osdk new [OPTIONS] <name>");
}

#[test]
fn cli_build_help_message() {
    let output = cargo_osdk(["build", "-h"]).output().unwrap();
    assert_success(&output);
    assert_stdout_contains_msg(&output, "cargo osdk build [OPTIONS]");
}

#[test]
fn cli_reports_invalid_manifest_after_utf8_comment() {
    const PARSE_METADATA_EXIT_CODE: i32 = 5;

    let project = tempfile::tempdir().unwrap();
    fs::write(
        project.path().join("Cargo.toml"),
        r#"[package]
name = "manifest-test"
version = "0.1.0"

[lib]
path = "lib.rs"

[workspace]
"#,
    )
    .unwrap();
    fs::write(project.path().join("lib.rs"), "").unwrap();
    // The old diagnostic started its excerpt 20 bytes before the invalid key,
    // which lands inside one of the comment's three-byte characters.
    fs::write(
        project.path().join("OSDK.toml"),
        format!("# {}\nunknown = true\n", "中".repeat(16)),
    )
    .unwrap();

    let output = cargo_osdk(["build"])
        .current_dir(project.path())
        .output()
        .unwrap();
    let stderr = String::from_utf8_lossy(&output.stderr);

    assert_eq!(
        output.status.code(),
        Some(PARSE_METADATA_EXIT_CODE),
        "{stderr}"
    );
    assert!(stderr.contains("OSDK.toml"), "{stderr}");
    assert!(stderr.contains("line 2"), "{stderr}");
    assert!(stderr.contains("unknown field `unknown`"), "{stderr}");
}

#[test]
fn cli_run_help_message() {
    let output = cargo_osdk(["run", "-h"]).output().unwrap();
    assert_success(&output);
    assert_stdout_contains_msg(&output, "cargo osdk run [OPTIONS]");
}

#[test]
fn cli_test_help_message() {
    let output = cargo_osdk(["test", "-h"]).output().unwrap();
    assert_success(&output);
    assert_stdout_contains_msg(&output, "cargo osdk test [OPTIONS] [TESTNAME]");
}

#[test]
fn cli_check_help_message() {
    let output = cargo_osdk(["check", "-h"]).output().unwrap();
    assert_success(&output);
    assert_stdout_contains_msg(&output, "cargo osdk check");
}

#[test]
fn cli_clippy_help_message() {
    let output = cargo_osdk(["clippy", "-h"]).output().unwrap();
    assert_success(&output);
    assert_stdout_contains_msg(&output, "cargo osdk clippy");
}

#[test]
fn cli_new_crate_with_hyphen() {
    let output = cargo_osdk(["new", "--kernel", "my-first-os"])
        .output()
        .unwrap();
    assert_success(&output);
    assert!(fs::metadata("my-first-os").is_ok());
    let _ = fs::remove_dir_all("my-first-os");
}
