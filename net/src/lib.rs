//! HTTP and HTTPS for the app: `fetch` in the host, and images in the drawing library.
//! Certificates are checked against the system's, and the usual proxy variables are obeyed.

mod body;
mod ffi;
mod utf8;

use std::collections::HashMap;
use std::future::{Future, poll_fn};
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::pin::pin;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{LazyLock, Mutex, mpsc};
use std::task::Poll;
use std::time::Duration;

use tokio::sync::oneshot;

pub use body::{Body, Part};

pub struct Request {
    pub method: String,
    pub url: String,
    pub headers: Vec<(String, String)>,
    pub body: Body,
    pub timeout: Option<Duration>,
    /// Hand over the body as it arrives, cut between characters; else once, when it is all here.
    pub incremental: bool,
}

pub enum Event<'a> {
    Response {
        status: u16,
        headers: Vec<(String, String)>,
    },
    Body {
        data: &'a [u8],
        received: u64,
        total: Option<u64>,
    },
    /// Always the last event, and said exactly once.
    Done(Result<(), Failure>),
}

pub enum Failure {
    Cancelled,
    TimedOut,
    Error(String),
}

struct Net {
    runtime: tokio::runtime::Runtime,
    client: Result<reqwest::Client, String>,
    /// For servers on this machine, as Metro is: a proxy could not reach them.
    local: Result<reqwest::Client, String>,
    running: Mutex<HashMap<u64, oneshot::Sender<()>>>,
    next: AtomicU64,
}

static NET: LazyLock<Net> = LazyLock::new(|| {
    let mut runtime = tokio::runtime::Builder::new_multi_thread();
    runtime.worker_threads(1).enable_all();
    Net {
        runtime: runtime.build().expect("networking runtime"),
        // These fail on a machine with no certificates to trust: each request then says so.
        client: client(reqwest::Client::builder()),
        local: client(reqwest::Client::builder().no_proxy()),
        running: Mutex::default(),
        next: AtomicU64::new(1),
    }
});

fn client(builder: reqwest::ClientBuilder) -> Result<reqwest::Client, String> {
    builder.build().map_err(|e| describe(&e))
}

/// The cause says what went wrong; the outer error only that something did.
fn describe(error: &dyn std::error::Error) -> String {
    let mut text = error.to_string();
    let mut cause = error.source();
    while let Some(error) = cause {
        text = format!("{text}: {error}");
        cause = error.source();
    }
    text
}

/// Starts a request. `on_event` is called on the networking thread, so it must not block.
pub fn send(request: Request, mut on_event: impl FnMut(Event) + Send + 'static) -> u64 {
    let id = NET.next.fetch_add(1, Ordering::Relaxed);
    let (cancel, cancelled) = oneshot::channel();
    NET.running.lock().expect("requests").insert(id, cancel);
    NET.runtime.spawn(async move {
        let timeout = request.timeout;
        let work = async {
            let run = contained(run(request, &mut on_event));
            match timeout {
                Some(limit) => match tokio::time::timeout(limit, run).await {
                    Ok(done) => done,
                    Err(_) => Err(Failure::TimedOut),
                },
                None => run.await,
            }
        };
        let done = tokio::select! {
            _ = cancelled => Err(Failure::Cancelled),
            done = work => done,
        };
        NET.running.lock().expect("requests").remove(&id);
        on_event(Event::Done(done));
    });
    id
}

pub fn cancel(id: u64) {
    // Dropping the sender is what the request waits for.
    NET.running.lock().expect("requests").remove(&id);
}

/// A panic fails the request: it would otherwise never be `Done`.
async fn contained(work: impl Future<Output = Result<(), Failure>>) -> Result<(), Failure> {
    let mut work = pin!(work);
    poll_fn(|context| {
        catch_unwind(AssertUnwindSafe(|| work.as_mut().poll(context)))
            .unwrap_or_else(|_| Poll::Ready(Err(Failure::Error("networking failed".into()))))
    })
    .await
}

async fn run(request: Request, on_event: &mut impl FnMut(Event)) -> Result<(), Failure> {
    let failed = |e: &dyn std::error::Error| Failure::Error(describe(e));
    let url = reqwest::Url::parse(&request.url).map_err(|e| failed(&e))?;
    let local = matches!(url.host_str(), Some("localhost" | "127.0.0.1" | "[::1]"));
    let client = if local { &NET.local } else { &NET.client };
    let client = client.as_ref().map_err(|e| Failure::Error(e.clone()))?;
    let method = reqwest::Method::from_bytes(request.method.as_bytes()).map_err(|e| failed(&e))?;
    let builder = client.request(method, url);
    let builder = request.body.put(builder, request.headers).await.map_err(Failure::Error)?;
    let mut response = builder.send().await.map_err(|e| failed(&e))?;

    let headers = response.headers().iter();
    let headers = headers
        .map(|(k, v)| (k.to_string(), String::from_utf8_lossy(v.as_bytes()).into_owned()))
        .collect();
    on_event(Event::Response { status: response.status().as_u16(), headers });

    let total = response.content_length();
    let (mut held, mut received) = (Vec::new(), 0);
    while let Some(chunk) = response.chunk().await.map_err(|e| failed(&e))? {
        received += chunk.len() as u64;
        held.extend_from_slice(&chunk);
        if request.incremental {
            let whole = utf8::whole(&held);
            if whole > 0 {
                on_event(Event::Body { data: &held[..whole], received, total });
                held.drain(..whole);
            }
        }
    }
    if !request.incremental || !held.is_empty() {
        on_event(Event::Body { data: &held, received, total });
    }
    Ok(())
}

/// The body of a successful GET of at most `limit` bytes. Blocks, so not for the app's threads.
pub fn get(url: &str, limit: usize) -> Option<Vec<u8>> {
    let request = Request {
        method: "GET".into(),
        url: url.into(),
        headers: Vec::new(),
        body: Body::None,
        timeout: Some(Duration::from_secs(30)),
        incremental: true,
    };
    let (answer, answered) = mpsc::channel();
    let (mut body, mut wanted) = (Vec::new(), false);
    let id = send(request, move |event| match event {
        Event::Response { status, .. } => wanted = (200..300).contains(&status),
        Event::Body { data, .. } => {
            body.extend_from_slice(data);
            if body.len() > limit {
                wanted = false;
                let _ = answer.send(None);
            }
        }
        Event::Done(done) => {
            let body = std::mem::take(&mut body);
            let _ = answer.send((wanted && done.is_ok()).then_some(body));
        }
    });
    let body = answered.recv().ok().flatten();
    cancel(id);
    body
}
