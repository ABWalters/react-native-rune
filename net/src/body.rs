//! What a request sends.

use reqwest::header::{CONTENT_TYPE, HeaderMap, HeaderName, HeaderValue};
use reqwest::multipart::{Form, Part as FormPart};
use reqwest::{RequestBuilder, Url};

pub enum Body {
    None,
    Bytes(Vec<u8>),
    Form(Vec<Part>),
}

/// One field of a form: text, or the file at `uri` (a path or a `file:` URL).
pub struct Part {
    pub name: String,
    pub headers: Vec<(String, String)>,
    pub text: Option<String>,
    pub uri: Option<String>,
}

impl Body {
    pub(crate) async fn put(
        self,
        builder: RequestBuilder,
        headers: Vec<(String, String)>,
    ) -> Result<RequestBuilder, String> {
        let mut map = HeaderMap::new();
        for (name, value) in headers {
            let bad = || format!("bad header {name}");
            let key = HeaderName::from_bytes(name.as_bytes()).map_err(|_| bad())?;
            map.append(key, HeaderValue::from_str(&value).map_err(|_| bad())?);
        }
        Ok(match self {
            Body::None => builder.headers(map),
            Body::Bytes(bytes) => builder.headers(map).body(bytes),
            Body::Form(parts) => {
                // The form names its own boundary.
                map.remove(CONTENT_TYPE);
                let mut form = Form::new();
                for part in parts {
                    let (name, part) = part.read().await?;
                    form = form.part(name, part);
                }
                builder.headers(map).multipart(form)
            }
        })
    }
}

impl Part {
    async fn read(self) -> Result<(String, FormPart), String> {
        let header = |wanted: &str| {
            let found = self.headers.iter().find(|(k, _)| k.eq_ignore_ascii_case(wanted));
            found.map(|(_, v)| v.as_str())
        };
        let mut part = match (&self.text, &self.uri) {
            (Some(text), _) => FormPart::text(text.clone()),
            (None, Some(uri)) => {
                let path = match Url::parse(uri) {
                    Ok(url) if url.scheme() == "file" => url.to_file_path().ok(),
                    Ok(url) if url.scheme().len() > 1 => None,
                    _ => Some(uri.into()),
                };
                let path = path.ok_or_else(|| format!("cannot send {uri}"))?;
                let read = tokio::task::spawn_blocking(move || std::fs::read(path)).await;
                let bytes = read.map_err(|e| e.to_string())?.map_err(|e| format!("{uri}: {e}"))?;
                FormPart::bytes(bytes)
            }
            (None, None) => return Err(format!("form field {} is empty", self.name)),
        };
        if let Some(rest) = header("content-disposition").and_then(|v| v.split_once("filename=\""))
        {
            part = part.file_name(rest.1.split('"').next().unwrap_or_default().to_owned());
        }
        if let Some(kind) = header("content-type") {
            part = part.mime_str(kind).map_err(|e| e.to_string())?;
        }
        Ok((self.name, part))
    }
}
