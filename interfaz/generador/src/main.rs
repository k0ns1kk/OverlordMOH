//! Genera los recursos del marcador: abre interfaz/recursos.html en Chrome sin ventana y guarda lo dibujado en el código.
use std::{
    fmt::Write as _,
    fs,
    io::{BufRead, BufReader, Read, Write as _},
    net::{TcpListener, TcpStream},
    path::Path,
    process::{Command, Stdio},
    thread::sleep,
    time::{Duration, Instant},
};

const TABLA: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

fn a_base64(d: &[u8]) -> String {
    d.chunks(3)
        .flat_map(|c| {
            let n = (c[0] as u32) << 16 | (*c.get(1).unwrap_or(&0) as u32) << 8 | *c.get(2).unwrap_or(&0) as u32;
            (0..4).map(move |i| if i <= c.len() { TABLA[(n >> (18 - 6 * i) & 63) as usize] as char } else { '=' })
        })
        .collect()
}

fn de_base64(t: &str) -> Vec<u8> {
    let (mut o, mut n, mut b) = (Vec::new(), 0u32, 0);
    for v in t.bytes().filter_map(|c| TABLA.iter().position(|&x| x == c)) {
        n = n << 6 | v as u32;
        b += 6;
        if b >= 8 {
            b -= 8;
            o.push((n >> b) as u8);
        }
    }
    o
}

fn generar(raiz: &Path) -> Result<(), String> {
    let dir = raiz.join("interfaz");
    let leer = |n: &str| fs::read(dir.join(n)).map_err(|e| format!("{n}: {e}"));
    let html = String::from_utf8(leer("recursos.html")?).map_err(|e| e.to_string())?;
    let html = html.replace("{{REFERENCIA}}", &format!("data:image/png;base64,{}", a_base64(&leer("referencia.png")?)));
    let t = dibujar(&html)?;
    if !t.contains("@@FIN") {
        return Err(t.chars().take(300).collect());
    }
    let mut c = String::from("// Generated from interfaz/recursos.html, do not edit\n");
    let (mut indice, mut total) = (String::new(), 0);
    for (i, l) in t.lines().filter_map(|l| l.split_once("@@ ").map(|x| x.1)).enumerate() {
        let v: Vec<&str> = l.split(' ').collect();
        let d = de_base64(v.get(2).ok_or("línea incompleta")?);
        total += d.len();
        let _ = write!(c, "static const unsigned char asset{i}[] = {{");
        for (k, b) in d.iter().enumerate() {
            let _ = write!(c, "{}{b},", if k % 40 == 0 { "\n" } else { "" });
        }
        c += "\n};\n";
        let _ = writeln!(indice, "    {{\"{}\", asset{i}, sizeof(asset{i}), {}}},", v[0], v[1]);
    }
    let _ = write!(c, "static const uiAsset_t uiAssets[] = {{\n{indice}}};\n");
    fs::write(raiz.join("code/qcommon/ui_assets_data.h"), c).map_err(|e| e.to_string())?;
    println!("recursos: {} KB comprimidos", total / 1024);
    Ok(())
}

/// Sirve la página solo en 127.0.0.1 y espera a que ella misma devuelva lo dibujado.
fn dibujar(html: &str) -> Result<String, String> {
    let l = TcpListener::bind("127.0.0.1:0").map_err(|e| e.to_string())?;
    l.set_nonblocking(true).map_err(|e| e.to_string())?;
    let puerto = l.local_addr().map_err(|e| e.to_string())?.port();
    let mut chrome = Command::new(r"C:\Program Files\Google\Chrome\Application\chrome.exe")
        .args(["--headless=new", "--disable-gpu", "--no-first-run", "--remote-debugging-port=0"])
        .arg(format!("--user-data-dir={}", std::env::temp_dir().join("overlordmoh-interfaz").display()))
        .arg(format!("http://127.0.0.1:{puerto}/"))
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn()
        .map_err(|e| e.to_string())?;
    let t = Instant::now();
    let r = loop {
        if t.elapsed().as_secs() > 40 {
            break Err("Chrome no respondió".into());
        }
        let Ok((mut s, _)) = l.accept() else {
            sleep(Duration::from_millis(20));
            continue;
        };
        if let Some(cuerpo) = atender(&mut s, html) {
            break Ok(cuerpo);
        }
    };
    let _ = chrome.kill();
    let _ = chrome.wait();
    r
}

fn atender(s: &mut TcpStream, html: &str) -> Option<String> {
    s.set_nonblocking(false).ok()?;
    s.set_read_timeout(Some(Duration::from_secs(10))).ok()?;
    let mut r = BufReader::new(s.try_clone().ok()?);
    let (mut linea, mut primera, mut largo) = (String::new(), String::new(), 0usize);
    while r.read_line(&mut linea).ok()? > 0 && linea.trim() != "" {
        if primera.is_empty() {
            primera = linea.clone();
        }
        if let Some(v) = linea.to_ascii_lowercase().strip_prefix("content-length:") {
            largo = v.trim().parse().ok()?;
        }
        linea.clear();
    }
    if primera.starts_with("POST") {
        let mut b = vec![0; largo.min(64 << 20)];
        r.read_exact(&mut b).ok()?;
        let _ = s.write_all(b"HTTP/1.1 204 OK\r\nConnection: close\r\n\r\n");
        return String::from_utf8(b).ok();
    }
    let (c, t) = if primera.starts_with("GET / ") { ("200 OK", html) } else { ("404 Not Found", "") };
    let _ = s.write_all(format!("HTTP/1.1 {c}\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{t}", t.len()).as_bytes());
    None
}

fn main() {
    let raiz = Path::new(env!("CARGO_MANIFEST_DIR")).join("../..");
    if let Err(e) = generar(&raiz) {
        eprintln!("{e}");
        std::process::exit(1);
    }
}
