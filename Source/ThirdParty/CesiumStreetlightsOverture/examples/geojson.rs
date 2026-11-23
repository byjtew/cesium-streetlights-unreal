//! Saves the Overture roads of an area as GeoJSON:
//! `cargo run --release --example geojson -- <west> <south> <east> <north> <file.geojson>`

use std::io::Write;

use cesium_streetlights_overture::{read_roads, Bounds};

fn main() -> Result<(), String> {
    let arguments: Vec<String> = std::env::args().skip(1).collect();
    let [west, south, east, north, file] = arguments.as_slice() else {
        return Err("expected <west> <south> <east> <north> <file.geojson>".to_owned());
    };
    let degrees = |text: &String| text.parse::<f64>().map_err(|error| format!("{text} is not a number of degrees: {error}"));
    let roads = read_roads(Bounds { west: degrees(west)?, south: degrees(south)?, east: degrees(east)?, north: degrees(north)? })?;

    let mut geojson = String::from(r#"{"type":"FeatureCollection","features":["#);
    for (index, road) in roads.iter().enumerate() {
        if index > 0 {
            geojson.push(',');
        }
        let coordinates: Vec<String> = road.points.iter().map(|point| format!("[{:.7},{:.7}]", point[0], point[1])).collect();
        geojson.push_str(&format!(
            r#"{{"type":"Feature","properties":{{"class":{}}},"geometry":{{"type":"LineString","coordinates":[{}]}}}}"#,
            serde_json::Value::from(road.class.as_str()),
            coordinates.join(",")
        ));
    }
    geojson.push_str("]}");

    std::fs::File::create(file).and_then(|mut output| output.write_all(geojson.as_bytes())).map_err(|error| format!("could not write {file}: {error}"))?;
    println!("{} roads written to {file}", roads.len());
    Ok(())
}
