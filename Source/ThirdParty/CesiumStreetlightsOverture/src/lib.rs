//! Downloads the roads of an area from the latest Overture Maps release.
//!
//! Overture publishes its road segments as about a hundred GeoParquet files of several hundred megabytes each.
//! Only what covers the area is fetched: the STAC catalog tells which files overlap it, the statistics of their
//! row groups which parts of those files, and HTTP range requests bring just the columns that are needed.

use std::collections::HashMap;
use std::ffi::{c_char, c_void};
use std::io::Read;
use std::sync::{Arc, Mutex};

use bytes::Bytes;
use parquet::errors::{ParquetError, Result as ParquetResult};
use parquet::file::metadata::RowGroupMetaData;
use parquet::file::reader::{ChunkReader, FileReader, Length, SerializedFileReader};
use parquet::file::statistics::Statistics;
use parquet::record::{Field, Row};
use parquet::schema::types::Type;
use serde_json::Value;

const STAC_CATALOG: &str = "https://stac.overturemaps.org/catalog.json";
const USER_AGENT: &str = "cesium-streetlights-unreal";
const BLOCK_SIZE: u64 = 1 << 20;

/// In degrees
#[derive(Clone, Copy, Debug)]
pub struct Bounds {
    pub west: f64,
    pub south: f64,
    pub east: f64,
    pub north: f64,
}

impl Bounds {
    fn intersects(&self, other: &Bounds) -> bool {
        self.west <= other.east && other.west <= self.east && self.south <= other.north && other.south <= self.north
    }
}

#[derive(Debug, PartialEq)]
pub struct Road {
    pub class: String,
    /// [longitude, latitude] in degrees
    pub points: Vec<[f64; 2]>,
}

/// The roads of the latest Overture release that overlap the bounds, without their parts in a tunnel.
pub fn read_roads(bounds: Bounds) -> Result<Vec<Road>, String> {
    read_roads_with_progress(bounds, &mut |_| true)
}

/// Same as `read_roads`. `progress` is given the fraction of the download that is done, and returns false to
/// cancel it.
pub fn read_roads_with_progress(bounds: Bounds, progress: &mut dyn FnMut(f32) -> bool) -> Result<Vec<Road>, String> {
    let agent = ureq::AgentBuilder::new().user_agent(USER_AGENT).build();

    let catalog = get_json(&agent, STAC_CATALOG)?;
    let release = catalog["latest"].as_str().ok_or("the Overture catalog names no latest release")?;
    let collection_url = format!("https://stac.overturemaps.org/{release}/transportation/segment/collection.json");
    let collection = get_json(&agent, &collection_url)?;

    let mut roads = Vec::new();
    let item_urls = overlapping_items(&collection, &collection_url, &bounds)?;
    for (index, item_url) in item_urls.iter().enumerate() {
        let item = get_json(&agent, item_url)?;
        let asset = &item["assets"]["aws"];
        let url = asset["href"].as_str().ok_or("an Overture file has no download address")?;
        let length = asset["file:size"].as_u64().ok_or("an Overture file has no size")?;
        let mut file_progress = |done: f32| progress((index as f32 + done) / item_urls.len() as f32);
        read_file_roads(HttpFile::new(agent.clone(), url.to_owned(), length), &bounds, &mut roads, &mut file_progress)?;
    }
    Ok(roads)
}

fn get_json(agent: &ureq::Agent, url: &str) -> Result<Value, String> {
    agent
        .get(url)
        .call()
        .map_err(|error| format!("could not download {url}: {error}"))?
        .into_json()
        .map_err(|error| format!("{url} is not JSON: {error}"))
}

/// The collection lists the bounding box of the whole release, then the one of each file, in the order of its items.
fn overlapping_items(collection: &Value, collection_url: &str, bounds: &Bounds) -> Result<Vec<String>, String> {
    let boxes = collection["extent"]["spatial"]["bbox"].as_array().ok_or("the Overture collection has no bounding boxes")?;
    let items: Vec<&str> = collection["links"]
        .as_array()
        .ok_or("the Overture collection has no links")?
        .iter()
        .filter(|link| link["rel"] == "item")
        .filter_map(|link| link["href"].as_str())
        .collect();
    if boxes.len() != items.len() + 1 {
        return Err(format!("the Overture collection lists {} files but {} bounding boxes", items.len(), boxes.len()));
    }

    let base = collection_url.rsplit_once('/').map_or("", |(base, _)| base);
    let mut overlapping = Vec::new();
    for (item, item_box) in items.iter().zip(&boxes[1..]) {
        let corner = |index: usize| item_box[index].as_f64().ok_or("an Overture bounding box is not made of numbers");
        let item_bounds = Bounds { west: corner(0)?, south: corner(1)?, east: corner(2)?, north: corner(3)? };
        if item_bounds.intersects(bounds) {
            overlapping.push(match item.strip_prefix("./") {
                Some(relative) => format!("{base}/{relative}"),
                None => (*item).to_owned(),
            });
        }
    }
    Ok(overlapping)
}

/// A remote file read through HTTP range requests, a block at a time.
struct HttpFile {
    agent: ureq::Agent,
    url: String,
    length: u64,
    blocks: Mutex<HashMap<u64, Bytes>>,
}

impl HttpFile {
    fn new(agent: ureq::Agent, url: String, length: u64) -> Arc<Self> {
        Arc::new(Self { agent, url, length, blocks: Mutex::new(HashMap::new()) })
    }

    fn block(&self, index: u64) -> ParquetResult<Bytes> {
        if let Some(block) = self.blocks.lock().unwrap().get(&index) {
            return Ok(block.clone());
        }

        let start = index * BLOCK_SIZE;
        let end = (start + BLOCK_SIZE).min(self.length);
        let external = |error: &dyn std::fmt::Display| ParquetError::General(format!("could not download {}: {error}", self.url));
        let response = self
            .agent
            .get(&self.url)
            .set("Range", &format!("bytes={start}-{}", end - 1))
            .call()
            .map_err(|error| external(&error))?;
        let mut data = Vec::with_capacity((end - start) as usize);
        response.into_reader().take(end - start).read_to_end(&mut data).map_err(|error| external(&error))?;
        if data.len() as u64 != end - start {
            return Err(external(&"the server sent less than what was asked"));
        }

        let block = Bytes::from(data);
        self.blocks.lock().unwrap().insert(index, block.clone());
        Ok(block)
    }

    fn read_at(&self, start: u64, length: usize) -> ParquetResult<Bytes> {
        if start.checked_add(length as u64).map_or(true, |end| end > self.length) {
            return Err(ParquetError::EOF(format!("{} bytes at {start} are past the end of {}", length, self.url)));
        }

        let first_block = self.block(start / BLOCK_SIZE)?;
        let offset = (start % BLOCK_SIZE) as usize;
        if offset + length <= first_block.len() {
            return Ok(first_block.slice(offset..offset + length));
        }

        let mut data = Vec::with_capacity(length);
        data.extend_from_slice(&first_block[offset..]);
        let mut index = start / BLOCK_SIZE + 1;
        while data.len() < length {
            let block = self.block(index)?;
            let wanted = (length - data.len()).min(block.len());
            data.extend_from_slice(&block[..wanted]);
            index += 1;
        }
        Ok(Bytes::from(data))
    }
}

/// Newtype, as the traits of parquet cannot be implemented on an `Arc` from here.
struct HttpFileReader(Arc<HttpFile>);

struct HttpFileCursor {
    file: Arc<HttpFile>,
    position: u64,
}

impl Read for HttpFileCursor {
    fn read(&mut self, buffer: &mut [u8]) -> std::io::Result<usize> {
        let length = (buffer.len() as u64).min(self.file.length.saturating_sub(self.position)) as usize;
        // One block at most, so that reading a small header does not download what follows it
        let length = length.min((BLOCK_SIZE - self.position % BLOCK_SIZE) as usize);
        if length == 0 {
            return Ok(0);
        }
        let data = self.file.read_at(self.position, length).map_err(std::io::Error::other)?;
        buffer[..length].copy_from_slice(&data);
        self.position += length as u64;
        Ok(length)
    }
}

impl Length for HttpFileReader {
    fn len(&self) -> u64 {
        self.0.length
    }
}

impl ChunkReader for HttpFileReader {
    type T = HttpFileCursor;

    fn get_read(&self, start: u64) -> ParquetResult<Self::T> {
        Ok(HttpFileCursor { file: self.0.clone(), position: start })
    }

    fn get_bytes(&self, start: u64, length: usize) -> ParquetResult<Bytes> {
        self.0.read_at(start, length)
    }
}

const READ_COLUMNS: [&str; 5] = ["subtype", "class", "road_flags", "geometry", "bbox"];

fn read_file_roads(file: Arc<HttpFile>, bounds: &Bounds, roads: &mut Vec<Road>, progress: &mut dyn FnMut(f32) -> bool) -> Result<(), String> {
    let url = file.url.clone();
    let failed = |error: ParquetError| format!("could not read {url}: {error}");

    let reader = SerializedFileReader::new(HttpFileReader(file)).map_err(failed)?;
    let schema = reader.metadata().file_metadata().schema();
    let read_fields: Vec<_> = schema.get_fields().iter().filter(|field| READ_COLUMNS.contains(&field.name())).cloned().collect();
    if read_fields.len() != READ_COLUMNS.len() {
        return Err(format!("{url} does not have the columns of Overture road segments"));
    }
    let projection = Type::group_type_builder(schema.name()).with_fields(read_fields).build().map_err(failed)?;

    let row_groups: Vec<usize> = (0..reader.num_row_groups()).filter(|&index| row_group_may_overlap(reader.metadata().row_group(index), bounds)).collect();
    for (done, &index) in row_groups.iter().enumerate() {
        if !progress(done as f32 / row_groups.len() as f32) {
            return Err("cancelled".to_owned());
        }
        for row in reader.get_row_group(index).map_err(failed)?.get_row_iter(Some(projection.clone())).map_err(failed)? {
            add_row_roads(&row.map_err(failed)?, bounds, roads);
        }
    }
    Ok(())
}

/// Overture sorts its files spatially and stores the bounding box of each row in the `bbox` column, whose
/// statistics therefore bound the rows of a row group.
fn row_group_may_overlap(row_group: &RowGroupMetaData, bounds: &Bounds) -> bool {
    let range = |name: &str| {
        row_group.columns().iter().find(|column| column.column_path().string() == name).and_then(|column| match column.statistics()? {
            Statistics::Float(statistics) => Some((f64::from(*statistics.min_opt()?), f64::from(*statistics.max_opt()?))),
            Statistics::Double(statistics) => Some((*statistics.min_opt()?, *statistics.max_opt()?)),
            _ => None,
        })
    };
    match (range("bbox.xmin"), range("bbox.xmax"), range("bbox.ymin"), range("bbox.ymax")) {
        (Some((west, _)), Some((_, east)), Some((south, _)), Some((_, north))) => Bounds { west, south, east, north }.intersects(bounds),
        // Without statistics, the rows have to be looked at
        _ => true,
    }
}

fn add_row_roads(row: &Row, bounds: &Bounds, roads: &mut Vec<Road>) {
    let mut subtype = "";
    let mut class = "";
    let mut geometry: &[u8] = &[];
    let mut row_bounds = None;
    let mut tunnels = Vec::new();
    for (name, field) in row.get_column_iter() {
        match (name.as_str(), field) {
            ("subtype", Field::Str(value)) => subtype = value,
            ("class", Field::Str(value)) => class = value,
            ("geometry", Field::Bytes(value)) => geometry = value.data(),
            ("bbox", Field::Group(value)) => row_bounds = group_bounds(value),
            ("road_flags", Field::ListInternal(flags)) => tunnels = tunnel_ranges(flags.elements()),
            _ => {}
        }
    }

    if subtype != "road" || row_bounds.is_some_and(|row_bounds| !row_bounds.intersects(bounds)) {
        return;
    }
    for line in wkb_lines(geometry) {
        for points in without_ranges(&line, &tunnels) {
            roads.push(Road { class: class.to_owned(), points });
        }
    }
}

fn group_bounds(group: &Row) -> Option<Bounds> {
    let corner = |wanted: &str| {
        group.get_column_iter().find(|(name, _)| name.as_str() == wanted).and_then(|(_, field)| match field {
            Field::Float(value) => Some(f64::from(*value)),
            Field::Double(value) => Some(*value),
            _ => None,
        })
    };
    Some(Bounds { west: corner("xmin")?, south: corner("ymin")?, east: corner("xmax")?, north: corner("ymax")? })
}

/// The parts of a road that are in a tunnel, as fractions of its length. A flag without `between` applies to the
/// whole road.
fn tunnel_ranges(flags: &[Field]) -> Vec<(f64, f64)> {
    let mut ranges = Vec::new();
    for flag in flags {
        let Field::Group(flag) = flag else { continue };
        let mut is_tunnel = false;
        let mut range = (0.0, 1.0);
        for (name, field) in flag.get_column_iter() {
            match (name.as_str(), field) {
                ("values", Field::ListInternal(values)) => {
                    is_tunnel = values.elements().iter().any(|value| matches!(value, Field::Str(value) if value == "is_tunnel"));
                }
                ("between", Field::ListInternal(between)) => {
                    if let [Field::Double(start), Field::Double(end)] = between.elements() {
                        range = (start.clamp(0.0, 1.0), end.clamp(0.0, 1.0));
                    }
                }
                _ => {}
            }
        }
        if is_tunnel && range.0 < range.1 {
            ranges.push(range);
        }
    }
    ranges.sort_by(|a, b| a.0.total_cmp(&b.0));
    ranges
}

/// The line strings of a WKB line string or multi line string. Anything else, or malformed, gives nothing.
fn wkb_lines(wkb: &[u8]) -> Vec<Vec<[f64; 2]>> {
    fn geometry(data: &mut &[u8], lines: &mut Vec<Vec<[f64; 2]>>) -> Option<()> {
        let little_endian = take(data, 1)?[0] == 1;
        let u32_at = |data: &mut &[u8]| {
            let bytes: [u8; 4] = take(data, 4)?.try_into().ok()?;
            Some(if little_endian { u32::from_le_bytes(bytes) } else { u32::from_be_bytes(bytes) })
        };
        let f64_at = |data: &mut &[u8]| {
            let bytes: [u8; 8] = take(data, 8)?.try_into().ok()?;
            Some(if little_endian { f64::from_le_bytes(bytes) } else { f64::from_be_bytes(bytes) })
        };

        // ISO WKB adds 1000 per extra dimension to the type, EWKB sets its high bits
        let kind = u32_at(data)?;
        let extra_dimensions = match kind & 0x1FFF_FFFF {
            1000..=1999 | 2000..=2999 => 1,
            3000..=3999 => 2,
            _ => 0,
        } + (kind >> 31 & 1) + (kind >> 30 & 1);
        if kind & 0x2000_0000 != 0 {
            take(data, 4)?;
        }
        match kind & 0x1FFF_FFFF % 1000 {
            2 => {
                let count = u32_at(data)? as usize;
                let mut points = Vec::with_capacity(count.min(data.len() / 16));
                for _ in 0..count {
                    points.push([f64_at(data)?, f64_at(data)?]);
                    take(data, 8 * extra_dimensions as usize)?;
                }
                lines.push(points);
            }
            5 => {
                for _ in 0..u32_at(data)? {
                    geometry(data, lines)?;
                }
            }
            _ => return None,
        }
        Some(())
    }

    fn take<'a>(data: &mut &'a [u8], length: usize) -> Option<&'a [u8]> {
        if data.len() < length {
            return None;
        }
        let (taken, rest) = data.split_at(length);
        *data = rest;
        Some(taken)
    }

    let mut lines = Vec::new();
    let mut data = wkb;
    if geometry(&mut data, &mut lines).is_none() {
        lines.clear();
    }
    lines
}

/// The parts of the line outside of the sorted ranges, which are fractions of its length.
fn without_ranges(line: &[[f64; 2]], ranges: &[(f64, f64)]) -> Vec<Vec<[f64; 2]>> {
    if line.len() < 2 {
        return Vec::new();
    }
    if ranges.is_empty() {
        return vec![line.to_vec()];
    }

    let mut kept = Vec::new();
    let mut start = 0.0;
    for &(range_start, range_end) in ranges {
        if range_start > start {
            kept.push((start, range_start));
        }
        start = range_end.max(start);
    }
    if start < 1.0 {
        kept.push((start, 1.0));
    }

    // Longitudes shrink with the latitude: lengths are measured on a local plane
    let longitude_scale = line[0][1].to_radians().cos();
    let segment_length = |a: &[f64; 2], b: &[f64; 2]| ((b[0] - a[0]) * longitude_scale).hypot(b[1] - a[1]);
    let total: f64 = line.windows(2).map(|segment| segment_length(&segment[0], &segment[1])).sum();
    if total <= 0.0 {
        return Vec::new();
    }

    kept.into_iter()
        .filter_map(|(kept_start, kept_end)| {
            let (from, to) = (kept_start * total, kept_end * total);
            let mut points = Vec::new();
            let mut walked = 0.0;
            for segment in line.windows(2) {
                let length = segment_length(&segment[0], &segment[1]);
                let (segment_start, segment_end) = (walked, walked + length);
                walked = segment_end;
                if segment_end < from || segment_start > to || length <= 0.0 {
                    continue;
                }
                let point_at = |distance: f64| {
                    let ratio = ((distance - segment_start) / length).clamp(0.0, 1.0);
                    [segment[0][0] + (segment[1][0] - segment[0][0]) * ratio, segment[0][1] + (segment[1][1] - segment[0][1]) * ratio]
                };
                if points.is_empty() {
                    points.push(point_at(from));
                }
                points.push(point_at(to.min(segment_end)));
            }
            (points.len() >= 2).then_some(points)
        })
        .collect()
}

/// Little endian: the count of roads as a `u32`, then for each road the length of its class as a `u16`, its class
/// in UTF-8, the count of its points as a `u32`, and the longitude and the latitude of each point as `f64`.
fn serialize(roads: &[Road]) -> Vec<u8> {
    let mut data = Vec::new();
    data.extend_from_slice(&(roads.len() as u32).to_le_bytes());
    for road in roads {
        let class = &road.class.as_bytes()[..road.class.len().min(u16::MAX as usize)];
        data.extend_from_slice(&(class.len() as u16).to_le_bytes());
        data.extend_from_slice(class);
        data.extend_from_slice(&(road.points.len() as u32).to_le_bytes());
        for point in &road.points {
            data.extend_from_slice(&point[0].to_le_bytes());
            data.extend_from_slice(&point[1].to_le_bytes());
        }
    }
    data
}

/// Downloads the roads overlapping the bounds (in degrees) into a buffer laid out as described by `serialize`,
/// to release with `csl_overture_free`.
///
/// `progress`, if any, is called from this thread with the fraction of the download that is done and `user_data`.
/// It returns false to cancel the download.
///
/// Returns false on failure, after writing a null terminated message of at most `error_capacity` bytes to `error`.
///
/// # Safety
/// `out_data` and `out_length` must be valid for writes, and `error` for writes of `error_capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn csl_overture_read_roads(
    west: f64,
    south: f64,
    east: f64,
    north: f64,
    progress: Option<unsafe extern "C" fn(f32, *mut c_void) -> bool>,
    user_data: *mut c_void,
    out_data: *mut *mut u8,
    out_length: *mut usize,
    error: *mut c_char,
    error_capacity: usize,
) -> bool {
    let mut report = |done: f32| progress.map_or(true, |progress| progress(done, user_data));
    match read_roads_with_progress(Bounds { west, south, east, north }, &mut report) {
        Ok(roads) => {
            let data = serialize(&roads).into_boxed_slice();
            *out_length = data.len();
            *out_data = Box::into_raw(data).cast();
            true
        }
        Err(message) => {
            if error_capacity > 0 {
                let length = message.len().min(error_capacity - 1);
                std::ptr::copy_nonoverlapping(message.as_ptr(), error.cast(), length);
                *error.add(length) = 0;
            }
            false
        }
    }
}

/// # Safety
/// `data` and `length` must come from a successful `csl_overture_read_roads`, and be released only once.
#[no_mangle]
pub unsafe extern "C" fn csl_overture_free(data: *mut u8, length: usize) {
    if !data.is_null() {
        drop(Box::from_raw(std::ptr::slice_from_raw_parts_mut(data, length)));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn wkb_line(points: &[[f64; 2]]) -> Vec<u8> {
        let mut wkb = vec![1];
        wkb.extend_from_slice(&2u32.to_le_bytes());
        wkb.extend_from_slice(&(points.len() as u32).to_le_bytes());
        for point in points {
            wkb.extend_from_slice(&point[0].to_le_bytes());
            wkb.extend_from_slice(&point[1].to_le_bytes());
        }
        wkb
    }

    #[test]
    fn reads_wkb_lines() {
        let line = [[8.5, 47.3], [8.6, 47.4]];
        assert_eq!(wkb_lines(&wkb_line(&line)), vec![line.to_vec()]);

        let mut multi = vec![1];
        multi.extend_from_slice(&5u32.to_le_bytes());
        multi.extend_from_slice(&2u32.to_le_bytes());
        multi.extend_from_slice(&wkb_line(&line));
        multi.extend_from_slice(&wkb_line(&line));
        assert_eq!(wkb_lines(&multi).len(), 2);

        let truncated = &wkb_line(&line)[..20];
        assert!(wkb_lines(truncated).is_empty());
        assert!(wkb_lines(&[1, 1, 0, 0, 0]).is_empty());
    }

    #[test]
    fn cuts_tunnels_out() {
        let line = [[0.0, 0.0], [0.0, 1.0], [0.0, 2.0]];
        assert_eq!(without_ranges(&line, &[]), vec![line.to_vec()]);
        assert!(without_ranges(&line, &[(0.0, 1.0)]).is_empty());
        assert_eq!(
            without_ranges(&line, &[(0.25, 0.75)]),
            vec![vec![[0.0, 0.0], [0.0, 0.5]], vec![[0.0, 1.5], [0.0, 2.0]]]
        );
    }

    #[test]
    fn serializes_roads() {
        let data = serialize(&[Road { class: "primary".to_owned(), points: vec![[1.0, 2.0]] }]);
        assert_eq!(data.len(), 4 + 2 + 7 + 4 + 16);
        assert_eq!(&data[..4], &1u32.to_le_bytes());
    }

    /// Needs the network: `cargo test -- --ignored --nocapture`
    #[test]
    #[ignore]
    fn downloads_the_center_of_zurich() {
        let roads = read_roads(Bounds { west: 8.53, south: 47.37, east: 8.55, north: 47.38 }).unwrap();
        println!("{} roads, such as {:?}", roads.len(), roads.first());
        assert!(roads.len() > 100);
        assert!(roads.iter().any(|road| road.class == "residential"));
    }
}
