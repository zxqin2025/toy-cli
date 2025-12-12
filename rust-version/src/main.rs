mod cmd_node;
mod terminal;

use cmd_node::find_cmd;
use terminal::Terminal;

fn init_logger() {
    // Note: Rust's log crate already provides debug! Macros,
    // and they will be automatically optimized during compilation based on the log level and compilation configuration (i.e., "zero cost").
    // Usually, there is no need to define an empty debug by yourself! The macro

    // Debug build: Write to file: app.log
    #[cfg(debug_assertions)]
    {
        let log_file = std::fs::File::create("app.log").unwrap();
        env_logger::Builder::new()
            .target(env_logger::Target::Pipe(Box::new(log_file)))
            .filter(None, log::LevelFilter::Debug)
            .filter_level(log::LevelFilter::Info)
            .init();
    }

    // Release Build: do nothing in debug! macro
    #[cfg(not(debug_assertions))]
    env_logger::Builder::from_default_env()
        .filter(None, log::LevelFilter::Info)
        .init();
}

fn main() {
    init_logger();

    println!("New terminal and Run...");

    let mut terminal = Terminal::default().expect("Failed to initialize terminal");
    terminal.run();

    find_cmd(&String::from("123 456"));
}
