# Ocecco PDF Viewer

A fast, lightweight PDF viewer for Windows 11, written in C using Win32 API and Microsoft WebView2.

## Features

- **Fast**: Native C code with WebView2 rendering (Edge's built-in PDF viewer)
- **Lightweight**: Small executable, minimal memory footprint
- **Zero Dependencies**: Uses WebView2 runtime built into Windows 11
- **Single Instance**: Dragging files opens in existing window
- **Clean UI**: Native Windows look and feel
- **Keyboard Navigation**: Full keyboard support
- **Drag & Drop**: Simply drop PDF files onto the window

## Keyboard Shortcuts

| Key | Action |
|-----|--------|
| Ctrl+O | Open file |

WebView2's PDF viewer provides built-in zoom and page navigation controls.

## Building

### Prerequisites

1. **Visual Studio 2022** (or Build Tools for Visual Studio 2022)
2. **WebView2 SDK** (automatically installed via NuGet)

### Setup WebView2 SDK

```powershell
nuget.exe install Microsoft.Web.WebView2 -OutputDirectory packages
```

### Build

From Developer Command Prompt for VS 2022:

```batch
compile.bat
```

## Output

After building, `OceccoPDFViewer.exe` will be in the project root directory.

## Usage

```powershell
# Open with file dialog
.\OceccoPDFViewer.exe

# Open a specific PDF
.\OceccoPDFViewer.exe "path\to\document.pdf"

# Or drag and drop a PDF file onto the window
```

## Runtime Requirements

- **Windows 10/11**: WebView2 runtime is built into Windows 11 and available on most Windows 10 systems
- If WebView2 runtime is missing, download from: https://developer.microsoft.com/microsoft-edge/webview2/

## File Structure

```
pdf-viewer/
├── src/
│   └── main.c           # Main source file
├── packages/            # WebView2 SDK
├── compile.bat          # Build script
├── resource.h           # Resource definitions
├── resource.rc          # Resource file (icon)
├── logo.ico             # Application icon
├── logo.png             # Welcome screen logo
└── logo_data.h          # Base64 encoded logo
```

## License

MIT License
