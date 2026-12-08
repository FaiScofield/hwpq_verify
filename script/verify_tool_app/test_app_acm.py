"""
Copyright   : Copyright (c) 2026 by Rockchip. All right reserved.
FilePath    : acm_test_app.py
Author      : vance.wu@rock-chips.com
Date        : 2026-06-13
Description : ACM test application host window with reusable widget composition
"""

import logging
import os
import signal
import subprocess
import sys
from collections import deque

ACM_APP_VERSION = "v1.2"
CURRENT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(os.path.dirname(CURRENT_DIR))

if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

# 默认日志文件。打包后与 exe 同目录，源码运行时位于仓库根的 output/ 下
# （与 params_config.py、test_app_hsv.py 的路径约定一致）。
_LOG_BASE_DIR = os.path.dirname(sys.executable) if getattr(sys, "frozen", False) else PROJECT_ROOT
DEFAULT_LOG_FILE = os.path.join(_LOG_BASE_DIR, "output", "test_app_acm.log")

# 复用 script/utils.py 的 setup_logger（不再自定义 _setup_logging）：
# utils 顶部 basicConfig 已给 root 配好控制台 handler（g_plain_formatter 格式），
# 这里把 root level 置为 DEBUG 并挂上默认日志文件，各模块 logger propagate 到
# root 统一输出。日志文件不可写时退回仅控制台，不影响启动。
from script.utils import setup_logger

try:
    setup_logger(name=None, output=DEFAULT_LOG_FILE, loglevel="DEBUG")
except OSError:
    setup_logger(name=None, output=None, loglevel="DEBUG")


logger = logging.getLogger(__name__)


def _ensure_generated_ui_modules():
    """Regenerate ui_gen modules when they are missing or older than the source .ui files.

    PyInstaller 打包后跳过：ui_gen 模块已内置于可执行文件中，
    运行时不存在 .ui 源文件与 uic.cmd。
    """
    if getattr(sys, "frozen", False):
        return
    ui_pairs = (
        ("ui\\app_mainwindow.ui", "ui_gen\\app_mainwindow.py"),
        ("ui\\acm_ui.ui", "ui_gen\\acm_ui.py"),
        ("ui\\preview_ui.ui", "ui_gen\\preview_ui.py"),
        ("ui\\io_ui.ui", "ui_gen\\io_ui.py"),
    )
    needs_regen = False
    for src_rel, gen_rel in ui_pairs:
        src_path = os.path.join(CURRENT_DIR, src_rel)
        gen_path = os.path.join(CURRENT_DIR, gen_rel)
        if not os.path.exists(gen_path) or os.path.getmtime(gen_path) < os.path.getmtime(src_path):
            needs_regen = True
            break

    if not needs_regen:
        return

    logger.info("run auto uic to generate ui_gen modules...")
    cmd_path = os.path.join(CURRENT_DIR, "uic.cmd")
    if not os.path.isfile(cmd_path):
        raise RuntimeError(f"Missing UI generator script: {cmd_path}")

    result = subprocess.run(
        ["cmd", "/c", cmd_path],
        cwd=CURRENT_DIR,
        capture_output=True,
        text=True,
        shell=False,
    )
    if result.returncode != 0:
        output = "\n".join(part for part in (result.stdout.strip(), result.stderr.strip()) if part).strip()
        raise RuntimeError(f"Failed to generate UI files via uic.cmd\n{output}")


_ensure_generated_ui_modules()

from PySide6.QtCore import QSignalBlocker, QTimer, Qt
from PySide6.QtWidgets import (
    QApplication,
    QDialog,
    QHBoxLayout,
    QMainWindow,
    QMessageBox,
    QPlainTextEdit,
    QPushButton,
    QScrollArea,
    QVBoxLayout,
)

if __package__:
    from .ui_impl.io_ui_impl import IoUiController, IoUiWidget
    from .ui_impl.acm_ui_impl import AcmUiController, AcmUiWidget
    from .ui_impl.preview_ui_impl import PreviewUiController, PreviewUiWidget
    from .ui_gen.app_mainwindow import Ui_TestAppWindow
else:
    from ui_impl.io_ui_impl import IoUiController, IoUiWidget
    from ui_impl.acm_ui_impl import AcmUiController, AcmUiWidget
    from script.verify_tool_app.ui_impl.preview_ui_impl import PreviewUiController, PreviewUiWidget
    from ui_gen.app_mainwindow import Ui_TestAppWindow


class _LogViewerDialog(QDialog):
    """Non-modal read-only viewer for the application log file.

    Keeps a tail of the log (capped by block count) so huge log files do not
    grow the dialog memory without bound; "Reload" re-reads the file and
    "Open File" hands the raw file to the system default viewer.
    """

    TAIL_LINES = 20000

    def __init__(self, log_path: str, parent=None):
        super().__init__(parent)
        self._log_path = log_path
        self.setWindowTitle(f"App Log - {os.path.basename(log_path)}")
        self.resize(900, 600)
        layout = QVBoxLayout(self)
        self.text_edit = QPlainTextEdit(self)
        self.text_edit.setReadOnly(True)
        self.text_edit.setMaximumBlockCount(self.TAIL_LINES)
        self.text_edit.setLineWrapMode(QPlainTextEdit.LineWrapMode.NoWrap)
        layout.addWidget(self.text_edit)
        btn_row = QHBoxLayout()
        btn_row.addStretch(1)
        self.btn_reload = QPushButton("Reload", self)
        self.btn_open = QPushButton("Open File", self)
        btn_row.addWidget(self.btn_reload)
        btn_row.addWidget(self.btn_open)
        layout.addLayout(btn_row)
        self.btn_reload.clicked.connect(self.reload)
        self.btn_open.clicked.connect(self._open_file)

    def reload(self) -> None:
        """Load the log tail into the viewer and scroll to the newest line."""
        try:
            with open(self._log_path, "r", encoding="utf-8", errors="replace") as f:
                tail = deque(f, maxlen=self.TAIL_LINES)
            self.text_edit.setPlainText("".join(tail))
        except OSError as exc:
            self.text_edit.setPlainText(f"Failed to read log: {exc}")
        scrollbar = self.text_edit.verticalScrollBar()
        scrollbar.setValue(scrollbar.maximum())

    def _open_file(self) -> None:
        """Hand the raw log file to the system default viewer."""
        try:
            os.startfile(self._log_path)
        except OSError as exc:
            QMessageBox.warning(self, "App Log", f"Failed to open log file:\n{exc}")


class AcmTestAppWindow(QMainWindow):
    """Main window host that composes the ACM UI widgets."""

    def __init__(self):
        super().__init__()
        self.ui = Ui_TestAppWindow()
        self.ui.setupUi(self)
        self.setWindowTitle(f"ACM Test App {ACM_APP_VERSION}")
        # The host window .ui is shared across apps; set the ACM tab label here.
        self.ui.tabWidget_main.setTabText(
            self.ui.tabWidget_main.indexOf(self.ui.tab_module_host), "ACM Config")
        self._syncing_preview_action = False

        self.io_widget = IoUiWidget(self)
        self.acm_widget = AcmUiWidget(self)
        self.preview_widget = PreviewUiWidget(self)

        self._mount_host_page(self.ui.tab_io_host, self.io_widget, use_scroll_area=True)
        self._mount_host_page(self.ui.tab_module_host, self.acm_widget, use_scroll_area=True)

        self.preview_ctrl = PreviewUiController(
            self.preview_widget,
            parent_window=self,
            status_callback=self.ui.statusbar.showMessage,
            pixel_readout_provider=self._pixel_readout,
        )
        self.io_ctrl = IoUiController(
            self.io_widget,
            parent_window=self,
            on_input_loaded=self._on_input_loaded,
            on_load_config=lambda path: self.acm_ctrl.load_current_config(path),
            on_output_changed=self._on_output_config_changed,
            status_callback=self.ui.statusbar.showMessage,
            auto_load_defaults=False,
        )
        self.preview_ctrl.set_output_dir_getter(self.io_ctrl.get_output_dir)
        self.acm_ctrl = AcmUiController(
            self.acm_widget,
            parent_window=self,
            input_provider=lambda: self.preview_ctrl.input_frame,
            output_callback=self.preview_ctrl.set_output_image,
            status_callback=self.ui.statusbar.showMessage,
            config_path_getter=self.io_ctrl.get_config_path,
            config_path_setter=self.io_ctrl.set_config_path,
            work_size_provider=self.preview_ctrl.get_work_size,
            input_pixel_edit=self.preview_widget.ui.lineEdit_input_pixel,
            output_pixel_edit=self.preview_widget.ui.lineEdit_output_pixel,
            output_fmt_provider=self.io_ctrl.get_output_fmt_code,
            output_clrspc_provider=self.io_ctrl.get_output_clrspc,
            dock_host=self,
        )
        self.preview_ctrl.set_full_res_output_provider(self.acm_ctrl.get_full_res_output)
        self.preview_ctrl.set_pixel_selection_callback(self._on_preview_pixel_selection_changed)
        self._install_view_menu()
        self._log_dialog: _LogViewerDialog | None = None
        self.ui.actionAbout_This_App.triggered.connect(self._show_about)
        self.ui.actionAPP_LOG.triggered.connect(self._show_app_log)
        # Propagate ACM enabled state to preview for BothInLeft mode.
        self.acm_ctrl.ui.checkBox_enable_acm.toggled.connect(self.preview_ctrl.set_acm_enabled)
        self.preview_ctrl.set_acm_enabled(self.acm_ctrl.ui.checkBox_enable_acm.isChecked())
        # Keep actionPreview checked state in sync with dock visibility without re-entering toggle logic.
        self.preview_ctrl.preview_dock.visibilityChanged.connect(self._on_preview_dock_visibility_changed)
        self.io_ctrl.auto_load_defaults()
        self.ui.statusbar.showMessage("Ready")

    def _install_view_menu(self) -> None:
        """Wire the Preview action to toggle the preview dock visibility.

        The action is defined in app_mainwindow.ui as checkable /
        checked-by-default.  Toggling it shows or hides the preview dock.
        """
        action = self.ui.actionPreview
        action.toggled.connect(self._on_preview_action_toggled)

    def _on_preview_action_toggled(self, checked: bool) -> None:
        """Show or hide the preview dock."""
        if self._syncing_preview_action:
            return
        dock = self.preview_ctrl.preview_dock
        if dock is None:
            return
        dock.setVisible(checked)
        if checked and not self.dockWidgetArea(dock):
            self.addDockWidget(Qt.BottomDockWidgetArea, dock)

    def _on_preview_dock_visibility_changed(self, visible: bool) -> None:
        """Sync the View action without recursively toggling the dock."""
        if self.ui.actionPreview.isChecked() == visible:
            return
        self._syncing_preview_action = True
        blocker = QSignalBlocker(self.ui.actionPreview)
        self.ui.actionPreview.setChecked(visible)
        del blocker
        self._syncing_preview_action = False

    def _show_about(self) -> None:
        """Show the About dialog for the ACM test application."""
        QMessageBox.about(
            self,
            "About ACM Test App",
            f"<h3>ACM Test App {ACM_APP_VERSION}</h3>"
            "<p>ACM (Auto Color Management) verification and tuning tool:<br>"
            "algorithm/LUT editing with live preview, pixel readout and "
            "CModel EXE (acm_demo) cross verification.</p>"
            "<p>Copyright (c) 2026 by Rockchip Electronics Co., Ltd.</p>",
        )

    def _show_app_log(self) -> None:
        """Open the non-modal log viewer; reuse the existing instance."""
        if not os.path.isfile(DEFAULT_LOG_FILE):
            QMessageBox.information(
                self, "App Log", f"Log file not found:\n{DEFAULT_LOG_FILE}")
            return
        if self._log_dialog is None:
            self._log_dialog = _LogViewerDialog(DEFAULT_LOG_FILE, self)
        self._log_dialog.reload()
        self._log_dialog.show()
        self._log_dialog.raise_()
        self._log_dialog.activateWindow()

    def _mount_host_page(self, host_page, child_widget, use_scroll_area: bool = False):
        """Mount a reusable child widget into a host tab page."""
        layout = QVBoxLayout(host_page)
        layout.setContentsMargins(0, 0, 0, 0)
        if use_scroll_area:
            scroll_area = QScrollArea(host_page)
            scroll_area.setWidgetResizable(True)
            scroll_area.setFrameShape(QScrollArea.NoFrame)
            scroll_area.setHorizontalScrollBarPolicy(Qt.ScrollBarAsNeeded)
            scroll_area.setVerticalScrollBarPolicy(Qt.ScrollBarAsNeeded)
            scroll_area.setWidget(child_widget)
            layout.addWidget(scroll_area)
            return
        layout.addWidget(child_widget)

    def _pixel_readout(self, x_pos: int, y_pos: int, role: str) -> str:
        """Delegate preview pixel readout to the ACM processing caches (步骤 1~6)."""
        return self.acm_ctrl.readout_text(x_pos, y_pos, role)

    def _on_output_config_changed(self) -> None:
        """Re-run ACM processing when the output format/colorspace changes."""
        self.acm_ctrl.request_auto_run()

    def _on_input_loaded(self, frame, status_message):
        """Forward loaded input data to the preview and ACM controllers."""
        self.preview_ctrl.set_input_image(frame)
        self.preview_ctrl.set_output_image(None)
        self.acm_ctrl.clear_preview_h_marker()
        self.ui.statusbar.showMessage(status_message)
        self.acm_ctrl.request_auto_run()

    def _on_preview_pixel_selection_changed(self, selection: dict | None) -> None:
        """Bridge preview freeze state into the ACM H-axis marker overlay."""
        if not selection or not selection.get("frozen", False):
            self.acm_ctrl.clear_preview_h_marker()
            return
        self.acm_ctrl.update_preview_h_marker(selection["x"], selection["y"])

    def keyPressEvent(self, event):
        """Delegate preview hotkeys before falling back to the base window handler."""
        if self.preview_ctrl.handle_key_press(event):
            return
        super().keyPressEvent(event)


def main():
    """Launch the ACM test application host window."""
    app = QApplication(sys.argv)
    window = AcmTestAppWindow()
    window.show()
    # Ctrl+C（SIGINT）接管为 Qt 正常退出：Qt 事件循环停在 C++ 中，否则
    # KeyboardInterrupt 会从 Qt 回调里逃逸（PySide6 报 "Error calling Python
    # override of ..."）且程序不退出。空转 QTimer 让 Python 定期拿到执行权，
    # 信号才能被及时处理；_sigint_tick 需持有到 exec() 返回。
    signal.signal(signal.SIGINT, lambda *_: app.quit())
    _sigint_tick = QTimer(app)
    _sigint_tick.start(200)
    _sigint_tick.timeout.connect(lambda: None)
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
