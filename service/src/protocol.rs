//! Explicit little-endian decoding. No casts to Rust or C structures.
use std::io::{self, ErrorKind::InvalidData};

pub const INFO: u32 = 0x80006000;
pub const READ: u32 = 0x80006004;
pub const STATS: u32 = 0x80006008;
pub const LIMIT: u32 = 64;
pub const HEADER: usize = 32;
pub const RECORD: usize = 552;
pub const MAX_BYTES: usize = HEADER + LIMIT as usize * RECORD;

pub fn request(limit: u32) -> [u8; 8] {
    let mut bytes = [1, 0, 8, 0, 0, 0, 0, 0];
    bytes[4..].copy_from_slice(&limit.to_le_bytes());
    bytes
}

// Callers first establish the exact size of the containing byte slice.
// The only offsets are the fixed protocol offsets below.
fn field<const N: usize>(bytes: &[u8], offset: usize) -> [u8; N] {
    bytes[offset..offset + N]
        .try_into()
        .expect("checked layout")
}
fn word(b: &[u8], i: usize) -> u16 {
    u16::from_le_bytes(field(b, i))
}
fn dword(b: &[u8], i: usize) -> u32 {
    u32::from_le_bytes(field(b, i))
}
fn quad(b: &[u8], i: usize) -> u64 {
    u64::from_le_bytes(field(b, i))
}

fn invalid(msg: &'static str) -> io::Error {
    io::Error::new(InvalidData, msg)
}

pub fn info(b: &[u8]) -> io::Result<u32> {
    if b.len() != 24
        || word(b, 0) != 1
        || word(b, 2) != 24
        || dword(b, 4) != 32
        || dword(b, 8) != 552
        || dword(b, 12) != LIMIT
        || dword(b, 16) != 80
        || dword(b, 20) == 0
    {
        return Err(invalid("incompatible telemetry protocol"));
    }
    Ok(dword(b, 20))
}

#[derive(Debug, PartialEq)]
pub struct Stats {
    pub capacity: u32,
    pub depth: u32,
    pub peak: u32,
    pub produced: u64,
    pub enqueued: u64,
    pub dequeued: u64,
    pub dropped: u64,
    pub discarded: u64,
    pub creates: u64,
    pub exits: u64,
    pub next: u64,
}

pub fn stats(b: &[u8], capacity: u32) -> io::Result<Stats> {
    if b.len() != 80 || word(b, 0) != 1 || word(b, 2) != 80 || dword(b, 4) != capacity {
        return Err(invalid("bad statistics header"));
    }
    let s = Stats {
        capacity,
        depth: dword(b, 8),
        peak: dword(b, 12),
        produced: quad(b, 16),
        enqueued: quad(b, 24),
        dequeued: quad(b, 32),
        dropped: quad(b, 40),
        discarded: quad(b, 48),
        creates: quad(b, 56),
        exits: quad(b, 64),
        next: quad(b, 72),
    };
    if s.depth > s.peak
        || s.peak > capacity
        || s.produced != s.creates.saturating_add(s.exits)
        || s.produced != s.enqueued.saturating_add(s.dropped)
        || s.enqueued
            != s.dequeued
                .saturating_add(s.depth.into())
                .saturating_add(s.discarded)
    {
        return Err(invalid("inconsistent statistics"));
    }
    Ok(s)
}

#[derive(Debug, PartialEq)]
pub enum Kind {
    Create,
    Terminate,
}

#[derive(Debug, PartialEq)]
pub struct Event {
    pub kind: Kind,
    pub pid: u64,
    pub parent: Option<u64>,
    pub ticks: i64,
    pub image: Option<String>,
    pub image_bytes: u16,
    pub truncated: bool,
    pub exact: bool,
}

fn event(b: &[u8]) -> io::Result<Event> {
    if b.len() != RECORD || word(b, 0) != 1 {
        return Err(invalid("bad event layout"));
    }
    let kind = match word(b, 2) {
        1 => Kind::Create,
        2 => Kind::Terminate,
        _ => return Err(invalid("unknown event type")),
    };
    let flags = word(b, 4);
    let image_bytes = word(b, 6);
    let len = usize::from(image_bytes);
    let parent = quad(b, 16);
    if flags & !7 != 0
        || flags & 6 == 6
        || (flags & 1 != 0) != (parent != 0)
        || len > 520
        || len % 2 != 0
        || (len == 0 && flags & 6 != 0)
        || (kind == Kind::Terminate && (flags != 0 || len != 0))
        || b[32 + len..].iter().any(|&v| v != 0)
    {
        return Err(invalid("invalid process event metadata"));
    }
    let image = if len == 0 {
        None
    } else {
        let units = b[32..32 + len]
            .as_chunks::<2>()
            .0
            .iter()
            .map(|pair| word(pair, 0));
        Some(
            char::decode_utf16(units)
                .collect::<Result<String, _>>()
                .map_err(|_| invalid("invalid UTF-16 image"))?,
        )
    };
    Ok(Event {
        kind,
        pid: quad(b, 8),
        parent: (parent != 0).then_some(parent),
        ticks: i64::from_le_bytes(field(b, 24)),
        image,
        image_bytes,
        truncated: flags & 2 != 0,
        exact: flags & 4 != 0,
    })
}

#[derive(Debug)]
pub struct Batch {
    pub sequence: u64,
    pub dropped: u64,
    pub events: Vec<Event>,
}

pub fn batch(b: &[u8], limit: u32) -> io::Result<Batch> {
    if !(1..=LIMIT).contains(&limit)
        || b.len() < HEADER
        || word(b, 0) != 1
        || word(b, 2) != 32
        || dword(b, 4) != 552
    {
        return Err(invalid("bad batch layout"));
    }
    let payload = &b[HEADER..];
    let count = quad(b, 8);
    if count > u64::from(limit)
        || !payload.len().is_multiple_of(RECORD)
        || payload.len() / RECORD != count as usize
    {
        return Err(invalid("invalid batch count or length"));
    }
    // Decode the entire batch before exposing any event to a sink.
    let events = payload
        .as_chunks::<RECORD>()
        .0
        .iter()
        .map(|bytes| event(bytes))
        .collect::<io::Result<_>>()?;
    Ok(Batch {
        sequence: quad(b, 24),
        dropped: quad(b, 16),
        events,
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    fn fixture() -> Vec<u8> {
        let mut b = vec![0; 584];
        b[..8].copy_from_slice(&[1, 0, 32, 0, 40, 2, 0, 0]);
        b[8] = 1;
        b[32] = 1;
        b[34] = 1;
        b
    }
    #[test]
    fn reject_invalid_headers_and_lengths() {
        let mut b = fixture();
        assert!(batch(&b, 1).is_ok());
        for n in 0..584 {
            assert!(batch(&b[..n], 1).is_err());
        }
        for i in [0, 2, 4, 8, 32, 34, 36, 38, 48, 583] {
            let mut bad = b.clone();
            bad[i] = 255;
            assert!(batch(&bad, 1).is_err());
        }
        b[8..16].fill(255);
        assert!(batch(&b, 64).is_err());
        b = fixture();
        b.push(0);
        assert!(batch(&b, 1).is_err());
    }
    #[test]
    fn reject_bad_second_record() {
        let mut b = fixture();
        b.extend_from_within(32..);
        b[8] = 2;
        assert!(batch(&b, 1).is_err());
        assert!(batch(&b, 2).is_ok());
        b[584] = 2;
        assert!(batch(&b, 2).is_err());
    }
    #[test]
    fn utf16_and_flags() {
        let mut b = fixture();
        b[38..40].copy_from_slice(&520u16.to_le_bytes());
        b[580..].copy_from_slice(&[0x3d, 0xd8, 0, 0xde]);
        assert!(
            batch(&b, 1).unwrap().events[0]
                .image
                .as_ref()
                .unwrap()
                .ends_with('😀')
        );
        b[583] = 0;
        assert!(batch(&b, 1).is_err());
        for flags in [1, 2, 4, 6, 8] {
            let mut b = fixture();
            b[36] = flags;
            assert!(batch(&b, 1).is_err());
        }
        let mut b = fixture();
        b[34] = 2;
        b[38] = 2;
        assert!(batch(&b, 1).is_err());
    }
    #[test]
    fn reject_invalid_info_stats() {
        assert!(info(&[0; 24]).is_err());
        assert!(stats(&[0; 79], 1024).is_err());
        let mut s = [0; 80];
        s[0] = 1;
        s[2] = 80;
        s[5] = 4;
        assert!(stats(&s, 1024).is_ok());
        s[16] = 1;
        assert!(stats(&s, 1024).is_err());
    }
}
