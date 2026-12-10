// SPDX-License-Identifier: MPL-2.0

//! This module contains utilities for manipulating common Unix command-line arguments.

use std::{
    collections::{HashMap, hash_map::Entry},
    process,
};

use indexmap::IndexSet;

use crate::{error::Errno, error_msg};

/// Split a string of Unix arguments into an array of key-value strings or switches.
/// Positional arguments are not supported.
pub fn split_to_kv_array(args: &str) -> Vec<String> {
    let target = match shlex::split(args) {
        Some(v) => v,
        None => {
            error_msg!("Failed to parse unix args: {:#?}", args);
            process::exit(Errno::ParseMetadata as _);
        }
    };

    // Join the key value arguments as a single element
    let mut joined = Vec::<String>::new();
    let mut last_has_value = false;
    for elem in target {
        if !elem.starts_with('-')
            && !last_has_value
            && let Some(last) = joined.last_mut()
        {
            last.push(' ');
            last.push_str(&shlex::Quoter::new().quote(elem.as_str()).unwrap());
            last_has_value = true;
            continue;
        }

        joined.push(elem);
        last_has_value = false;
    }

    joined
}

/// Apply key-value pairs to an array of strings.
///
/// Preserve argument order. Append new keys and repeatable options.
/// Replace existing single-value options in place.
///
/// Options listed in `multi_value_keys` or repeated in the original `array`
/// are repeatable in both inputs.
pub fn apply_kv_array(
    array: &mut Vec<String>,
    args: &[String],
    separator: &str,
    multi_value_keys: &[&str],
) {
    let multi_value_keys = {
        let mut inferred_keys = infer_multi_value_keys(array, separator);
        for key in multi_value_keys {
            inferred_keys.insert(key.to_string());
        }
        inferred_keys
    };

    debug!("multi value keys: {:?}", multi_value_keys);

    let mut merged = Vec::with_capacity(array.len() + args.len());
    let mut positions = HashMap::new();
    for arg in array.drain(..).chain(args.iter().cloned()) {
        let key = match get_key(&arg, separator) {
            Some(key) if multi_value_keys.contains(&key) => {
                merged.push(arg);
                continue;
            }
            Some(key) => key,
            None => arg.clone(),
        };
        match positions.entry(key) {
            Entry::Occupied(entry) => merged[*entry.get()] = arg,
            Entry::Vacant(entry) => {
                entry.insert(merged.len());
                merged.push(arg);
            }
        }
    }
    *array = merged;
}

fn infer_multi_value_keys(array: &[String], separator: &str) -> IndexSet<String> {
    let mut multi_val_keys = IndexSet::new();

    let mut occurred_keys = IndexSet::new();
    for item in array {
        let Some(key) = get_key(item, separator) else {
            continue;
        };

        if occurred_keys.contains(&key) {
            multi_val_keys.insert(key);
        } else {
            occurred_keys.insert(key);
        }
    }

    multi_val_keys
}

pub fn get_key(item: &str, separator: &str) -> Option<String> {
    item.split_once(separator)
        .map(|(key, _value)| key.to_string())
}

#[cfg(test)]
pub mod test {
    use super::*;

    #[test]
    fn test_get_key() {
        let string1 = "init=/bin/init";
        let key = get_key(string1, "=").unwrap();
        assert_eq!(key.as_str(), "init");

        let string2 = "-m 8G";
        let key = get_key(string2, " ").unwrap();
        assert_eq!(key.as_str(), "-m");

        let string3 = "-device virtio-keyboard-pci,disable-legacy=on,disable-modern=off";
        let key = get_key(string3, " ").unwrap();
        assert_eq!(key.as_str(), "-device");

        let string4 = "-device";
        assert!(get_key(string4, " ").is_none());
    }

    #[test]
    fn test_apply_kv_array() {
        let qemu_args = &[
            "-enable-kvm",
            "-m 8G",
            "-device virtio-blk-pci,bus=pcie.0,addr=0x6,drive=x0,disable-legacy=on,disable-modern=off",
            "-device virtio-keyboard-pci,disable-legacy=on,disable-modern=off",
        ];

        let args = &["-m 100G", "-device ioh3420,id=pcie.0,chassis=1"];

        let expected = &[
            "-enable-kvm",
            "-m 100G",
            "-device virtio-blk-pci,bus=pcie.0,addr=0x6,drive=x0,disable-legacy=on,disable-modern=off",
            "-device virtio-keyboard-pci,disable-legacy=on,disable-modern=off",
            "-device ioh3420,id=pcie.0,chassis=1",
        ];

        let mut array = qemu_args.iter().map(ToString::to_string).collect();
        let args = args.iter().map(ToString::to_string).collect::<Vec<_>>();
        apply_kv_array(&mut array, &args, " ", &["-device"]);

        let expected: Vec<_> = expected.iter().map(ToString::to_string).collect();
        assert_eq!(expected, array);
    }

    #[test]
    fn test_split_kv_array() {
        let args = "-enable-kvm -object '{ \"qom-type\": \"tdx-guest\", \"id\": \"tdx0\", \"sept-ve-disable\": true, \"quote-generation-socket\": { \"type\": \"vsock\", \"cid\": \"1\", \"port\": \"4050\" } }'";

        let expected = &[
            "-enable-kvm",
            "-object '{ \"qom-type\": \"tdx-guest\", \"id\": \"tdx0\", \"sept-ve-disable\": true, \"quote-generation-socket\": { \"type\": \"vsock\", \"cid\": \"1\", \"port\": \"4050\" } }'",
        ];

        let array = split_to_kv_array(args);
        let expected: Vec<_> = expected.iter().map(ToString::to_string).collect();
        assert_eq!(expected, array);
    }
}
