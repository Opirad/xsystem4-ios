import UIKit
import UniformTypeIdentifiers

@objc(LauncherViewController)
final class LauncherViewController: UIViewController, UITableViewDataSource, UITableViewDelegate, UIDocumentPickerDelegate {
    private struct GameEntry {
        let title: String
        let path: String
        let folderName: String
        let saveFileCount: Int
        let saveBytes: Int64
    }

    private enum PickerMode {
        case gameFolder
        case saveZip(GameEntry)
        case saveFolder(GameEntry)
        case saveFiles(GameEntry)
    }

    @objc var onLaunchGame: ((String, String, String) -> Void)?

    private var games: [GameEntry] = []
    private var pickerMode: PickerMode = .gameFolder

    private let headerBanner = UIView()
    private let headerGradient = CAGradientLayer()
    private let tableView = UITableView(frame: .zero, style: .plain)
    private let encodingSegment = UISegmentedControl(items: ["Shift-JIS", "GBK"])
    private let toastLabel = UILabel()
    private var toastWorkItem: DispatchWorkItem?
    private var progressAlert: UIAlertController?

    private let bgColor = UIColor(red: 14/255, green: 17/255, blue: 23/255, alpha: 1.0)
    private let cardColor = UIColor(red: 24/255, green: 29/255, blue: 39/255, alpha: 1.0)
    private let accentBlue = UIColor(red: 59/255, green: 130/255, blue: 246/255, alpha: 1.0)

    override func viewDidLoad() {
        super.viewDidLoad()
        overrideUserInterfaceStyle = .dark
        view.backgroundColor = bgColor

        setupNavBar()
        setupHeader()
        setupTableView()
        setupToast()
        reloadGames()
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        headerGradient.frame = headerBanner.bounds
    }

    private func setupNavBar() {
        let appearance = UINavigationBarAppearance()
        appearance.configureWithOpaqueBackground()
        appearance.backgroundColor = bgColor
        appearance.titleTextAttributes = [.foregroundColor: UIColor.white]
        appearance.largeTitleTextAttributes = [.foregroundColor: UIColor.white]
        appearance.shadowColor = .clear
        navigationController?.navigationBar.prefersLargeTitles = true
        navigationController?.navigationBar.standardAppearance = appearance
        navigationController?.navigationBar.scrollEdgeAppearance = appearance
        navigationController?.navigationBar.compactAppearance = appearance
        navigationController?.navigationBar.tintColor = accentBlue

        title = "Библиотека"

        let refreshItem = UIBarButtonItem(
            image: UIImage(systemName: "arrow.clockwise"),
            style: .plain,
            target: self,
            action: #selector(reloadGames)
        )
        let importItem = UIBarButtonItem(
            image: UIImage(systemName: "plus"),
            style: .done,
            target: self,
            action: #selector(importGameFolder)
        )
        navigationItem.leftBarButtonItem = refreshItem
        navigationItem.rightBarButtonItem = importItem
    }

    private func setupHeader() {
        headerBanner.translatesAutoresizingMaskIntoConstraints = false
        headerBanner.layer.cornerRadius = 14
        headerBanner.clipsToBounds = true
        headerBanner.layer.borderWidth = 1
        headerBanner.layer.borderColor = UIColor.white.withAlphaComponent(0.08).cgColor

        headerGradient.colors = [
            UIColor(red: 28/255, green: 34/255, blue: 48/255, alpha: 1.0).cgColor,
            UIColor(red: 22/255, green: 27/255, blue: 38/255, alpha: 1.0).cgColor,
        ]
        headerGradient.startPoint = CGPoint(x: 0, y: 0)
        headerGradient.endPoint = CGPoint(x: 1, y: 1)
        headerBanner.layer.insertSublayer(headerGradient, at: 0)

        let encLabel = UILabel()
        encLabel.text = "Кодировка текста"
        encLabel.textColor = UIColor.white.withAlphaComponent(0.85)
        encLabel.font = .systemFont(ofSize: 14, weight: .medium)
        encLabel.setContentCompressionResistancePriority(.required, for: .horizontal)

        encodingSegment.selectedSegmentIndex = 0
        encodingSegment.backgroundColor = UIColor.black.withAlphaComponent(0.35)
        encodingSegment.selectedSegmentTintColor = accentBlue
        encodingSegment.setTitleTextAttributes([.foregroundColor: UIColor.white, .font: UIFont.systemFont(ofSize: 13, weight: .semibold)], for: .selected)
        encodingSegment.setTitleTextAttributes([.foregroundColor: UIColor.white.withAlphaComponent(0.75), .font: UIFont.systemFont(ofSize: 13, weight: .medium)], for: .normal)
        encodingSegment.widthAnchor.constraint(equalToConstant: 152).isActive = true

        let row = UIStackView(arrangedSubviews: [encLabel, encodingSegment])
        row.axis = .horizontal
        row.alignment = .center
        row.distribution = .equalSpacing
        row.spacing = 12
        row.translatesAutoresizingMaskIntoConstraints = false
        headerBanner.addSubview(row)

        view.addSubview(headerBanner)

        NSLayoutConstraint.activate([
            headerBanner.topAnchor.constraint(equalTo: view.safeAreaLayoutGuide.topAnchor, constant: 6),
            headerBanner.leadingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.leadingAnchor, constant: 16),
            headerBanner.trailingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.trailingAnchor, constant: -16),
            headerBanner.heightAnchor.constraint(equalToConstant: 48),

            row.leadingAnchor.constraint(equalTo: headerBanner.leadingAnchor, constant: 14),
            row.trailingAnchor.constraint(equalTo: headerBanner.trailingAnchor, constant: -10),
            row.centerYAnchor.constraint(equalTo: headerBanner.centerYAnchor),
        ])
    }

    private func setupTableView() {
        tableView.translatesAutoresizingMaskIntoConstraints = false
        tableView.backgroundColor = bgColor
        tableView.separatorStyle = .none
        tableView.dataSource = self
        tableView.delegate = self
        tableView.register(GameCardCell.self, forCellReuseIdentifier: GameCardCell.reuseId)
        tableView.contentInset = UIEdgeInsets(top: 6, left: 0, bottom: 24, right: 0)
        let rc = UIRefreshControl()
        rc.tintColor = accentBlue
        rc.addTarget(self, action: #selector(handlePullToRefresh(_:)), for: .valueChanged)
        tableView.refreshControl = rc
        view.addSubview(tableView)

        NSLayoutConstraint.activate([
            tableView.topAnchor.constraint(equalTo: headerBanner.bottomAnchor, constant: 6),
            tableView.leadingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.leadingAnchor),
            tableView.trailingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.trailingAnchor),
            tableView.bottomAnchor.constraint(equalTo: view.bottomAnchor),
        ])
    }

    private func setupToast() {
        toastLabel.translatesAutoresizingMaskIntoConstraints = false
        toastLabel.backgroundColor = UIColor(red: 30/255, green: 36/255, blue: 48/255, alpha: 0.96)
        toastLabel.textColor = .white
        toastLabel.font = .systemFont(ofSize: 13, weight: .semibold)
        toastLabel.textAlignment = .center
        toastLabel.numberOfLines = 2
        toastLabel.layer.cornerRadius = 18
        toastLabel.layer.borderWidth = 1
        toastLabel.layer.borderColor = UIColor.white.withAlphaComponent(0.14).cgColor
        toastLabel.clipsToBounds = true
        toastLabel.alpha = 0
        view.addSubview(toastLabel)

        NSLayoutConstraint.activate([
            toastLabel.centerXAnchor.constraint(equalTo: view.centerXAnchor),
            toastLabel.bottomAnchor.constraint(equalTo: view.safeAreaLayoutGuide.bottomAnchor, constant: -14),
            toastLabel.widthAnchor.constraint(lessThanOrEqualTo: view.safeAreaLayoutGuide.widthAnchor, multiplier: 0.86),
            toastLabel.heightAnchor.constraint(greaterThanOrEqualToConstant: 36),
        ])
    }

    private func showToast(_ text: String) {
        toastWorkItem?.cancel()
        toastLabel.text = "   \(text)   "
        UIView.animate(withDuration: 0.2) {
            self.toastLabel.alpha = 1
        }
        let item = DispatchWorkItem { [weak self] in
            UIView.animate(withDuration: 0.25) {
                self?.toastLabel.alpha = 0
            }
        }
        toastWorkItem = item
        DispatchQueue.main.asyncAfter(deadline: .now() + 2.6, execute: item)
    }

    private func showProgress(_ message: String) {
        let alert = UIAlertController(title: nil, message: message, preferredStyle: .alert)
        let spinner = UIActivityIndicatorView(style: .medium)
        spinner.color = .white
        spinner.translatesAutoresizingMaskIntoConstraints = false
        spinner.startAnimating()
        alert.view.addSubview(spinner)
        NSLayoutConstraint.activate([
            spinner.centerYAnchor.constraint(equalTo: alert.view.centerYAnchor),
            spinner.leadingAnchor.constraint(equalTo: alert.view.leadingAnchor, constant: 20),
        ])
        progressAlert = alert
        present(alert, animated: true)
    }

    private func hideProgress(_ completion: (() -> Void)? = nil) {
        guard let alert = progressAlert else {
            completion?()
            return
        }
        progressAlert = nil
        alert.dismiss(animated: true, completion: completion)
    }

    private func documentsURL() -> URL {
        FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
    }

    private func saveDirURL(for folderName: String) -> URL {
        documentsURL().appendingPathComponent("Saves").appendingPathComponent(folderName)
    }

    private func saveStats(for folderName: String) -> (count: Int, bytes: Int64) {
        let fm = FileManager.default
        let dir = saveDirURL(for: folderName)
        guard let enumerator = fm.enumerator(
            at: dir,
            includingPropertiesForKeys: [.isRegularFileKey, .fileSizeKey],
            options: [.skipsHiddenFiles]
        ) else {
            return (0, 0)
        }
        var count = 0
        var total: Int64 = 0
        for case let fileURL as URL in enumerator {
            guard let vals = try? fileURL.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey]),
                  vals.isRegularFile == true else {
                continue
            }
            count += 1
            total += Int64(vals.fileSize ?? 0)
        }
        return (count, total)
    }

    private func looksLikeGameDir(_ url: URL) -> Bool {
        let fm = FileManager.default
        if fm.fileExists(atPath: url.appendingPathComponent("AliceStart.ini").path)
            || fm.fileExists(atPath: url.appendingPathComponent("System40.ini").path) {
            return true
        }
        guard let items = try? fm.contentsOfDirectory(atPath: url.path) else {
            return false
        }
        return items.contains { $0.lowercased().hasSuffix(".ain") }
    }

    private func parseGameName(in dir: URL, fallback: String) -> String {
        for iniName in ["System40.ini", "AliceStart.ini"] {
            let iniURL = dir.appendingPathComponent(iniName)
            guard let data = try? Data(contentsOf: iniURL),
                  let text = String(data: data, encoding: .shiftJIS) ?? String(data: data, encoding: .utf8) else {
                continue
            }
            for line in text.components(separatedBy: .newlines) {
                let trimmed = line.trimmingCharacters(in: .whitespaces)
                if trimmed.lowercased().hasPrefix("gamename"), let eq = trimmed.firstIndex(of: "=") {
                    let value = String(trimmed[trimmed.index(after: eq)...])
                        .trimmingCharacters(in: .whitespaces)
                        .trimmingCharacters(in: CharacterSet(charactersIn: "\""))
                    if !value.isEmpty {
                        return value
                    }
                }
            }
        }
        return fallback
    }

    @objc private func handlePullToRefresh(_ sender: UIRefreshControl) {
        reloadGames()
        sender.endRefreshing()
    }

    @objc private func reloadGames() {
        let fm = FileManager.default
        let docs = documentsURL()
        var found: [GameEntry] = []

        if looksLikeGameDir(docs) {
            let name = parseGameName(in: docs, fallback: "Documents")
            let stats = saveStats(for: "Root")
            found.append(GameEntry(title: name, path: docs.path, folderName: "Root",
                                   saveFileCount: stats.count, saveBytes: stats.bytes))
        }

        if let children = try? fm.contentsOfDirectory(
            at: docs,
            includingPropertiesForKeys: [.isDirectoryKey],
            options: [.skipsHiddenFiles]
        ) {
            for child in children.sorted(by: { $0.lastPathComponent.localizedCaseInsensitiveCompare($1.lastPathComponent) == .orderedAscending }) {
                if child.lastPathComponent == "Saves" || child.lastPathComponent == "Snapshots" {
                    continue
                }
                let isDir = (try? child.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) ?? false
                if isDir && looksLikeGameDir(child) {
                    let title = parseGameName(in: child, fallback: child.lastPathComponent)
                    let stats = saveStats(for: child.lastPathComponent)
                    found.append(GameEntry(title: title, path: child.path, folderName: child.lastPathComponent,
                                           saveFileCount: stats.count, saveBytes: stats.bytes))
                }
            }
        }

        games = found
        tableView.reloadData()
        updateEmptyState()
    }

    private func updateEmptyState() {
        if !games.isEmpty {
            tableView.backgroundView = nil
            return
        }
        let container = UIView()
        let card = UIView()
        card.translatesAutoresizingMaskIntoConstraints = false
        card.backgroundColor = cardColor
        card.layer.cornerRadius = 20
        card.layer.borderWidth = 1
        card.layer.borderColor = UIColor.white.withAlphaComponent(0.08).cgColor
        container.addSubview(card)

        let icon = UIImageView(image: UIImage(systemName: "folder.badge.plus"))
        icon.tintColor = accentBlue
        icon.contentMode = .scaleAspectFit
        icon.translatesAutoresizingMaskIntoConstraints = false
        icon.widthAnchor.constraint(equalToConstant: 48).isActive = true
        icon.heightAnchor.constraint(equalToConstant: 40).isActive = true

        let titleLbl = UILabel()
        titleLbl.text = "Игры не найдены"
        titleLbl.textColor = .white
        titleLbl.font = .systemFont(ofSize: 20, weight: .bold)
        titleLbl.textAlignment = .center

        let descLbl = UILabel()
        descLbl.text = "Скопируйте папку с игрой (Rance03) в:\nФайлы → На iPhone → XSystem4\nили нажмите кнопку ниже."
        descLbl.textColor = UIColor.white.withAlphaComponent(0.70)
        descLbl.font = .systemFont(ofSize: 14)
        descLbl.numberOfLines = 0
        descLbl.textAlignment = .center

        let importBtn = UIButton(type: .system)
        importBtn.setTitle(" Добавить игру", for: .normal)
        importBtn.setImage(UIImage(systemName: "plus.circle.fill"), for: .normal)
        importBtn.tintColor = .white
        importBtn.backgroundColor = accentBlue
        importBtn.layer.cornerRadius = 14
        importBtn.heightAnchor.constraint(equalToConstant: 46).isActive = true
        importBtn.titleLabel?.font = .systemFont(ofSize: 16, weight: .semibold)
        importBtn.addTarget(self, action: #selector(importGameFolder), for: .touchUpInside)

        let stack = UIStackView(arrangedSubviews: [icon, titleLbl, descLbl, importBtn])
        stack.axis = .vertical
        stack.alignment = .center
        stack.spacing = 12
        stack.translatesAutoresizingMaskIntoConstraints = false
        card.addSubview(stack)

        NSLayoutConstraint.activate([
            card.centerXAnchor.constraint(equalTo: container.centerXAnchor),
            card.centerYAnchor.constraint(equalTo: container.centerYAnchor, constant: -16),
            card.widthAnchor.constraint(lessThanOrEqualToConstant: 420),
            card.leadingAnchor.constraint(greaterThanOrEqualTo: container.leadingAnchor, constant: 20),
            card.trailingAnchor.constraint(lessThanOrEqualTo: container.trailingAnchor, constant: -20),

            stack.topAnchor.constraint(equalTo: card.topAnchor, constant: 24),
            stack.bottomAnchor.constraint(equalTo: card.bottomAnchor, constant: -24),
            stack.leadingAnchor.constraint(equalTo: card.leadingAnchor, constant: 20),
            stack.trailingAnchor.constraint(equalTo: card.trailingAnchor, constant: -20),
            importBtn.widthAnchor.constraint(equalTo: stack.widthAnchor),
        ])

        tableView.backgroundView = container
    }

    @objc private func importGameFolder() {
        pickerMode = .gameFolder
        // Note: asCopy MUST NOT be true for .folder (causes NSInvalidArgumentException crash on iOS).
        let picker = UIDocumentPickerViewController(forOpeningContentTypes: [.folder])
        picker.delegate = self
        picker.allowsMultipleSelection = false
        present(picker, animated: true)
    }

    private func launchGame(_ entry: GameEntry) {
        UIImpactFeedbackGenerator(style: .medium).impactOccurred()
        let encoding = encodingSegment.selectedSegmentIndex == 1 ? "gbk" : "sjis"
        let saveDir = saveDirURL(for: entry.folderName)
        try? FileManager.default.createDirectory(at: saveDir, withIntermediateDirectories: true)
        onLaunchGame?(entry.path, saveDir.path, encoding)
    }

    private func exportSaves(for entry: GameEntry, sourceView: UIView) {
        UIImpactFeedbackGenerator(style: .light).impactOccurred()
        let saveDir = saveDirURL(for: entry.folderName)
        guard entry.saveFileCount > 0, FileManager.default.fileExists(atPath: saveDir.path) else {
            showToast("Нет сохранений для экспорта")
            return
        }

        let df = DateFormatter()
        df.dateFormat = "yyyyMMdd_HHmmss"
        let zipName = "\(entry.folderName)_saves_\(df.string(from: Date())).zip"
        let dstZip = FileManager.default.temporaryDirectory.appendingPathComponent(zipName)

        var coordError: NSError?
        var copyError: Error?
        NSFileCoordinator().coordinate(readingItemAt: saveDir, options: .forUploading, error: &coordError) { tempZip in
            do {
                let fm = FileManager.default
                if fm.fileExists(atPath: dstZip.path) {
                    try fm.removeItem(at: dstZip)
                }
                try fm.copyItem(at: tempZip, to: dstZip)
            } catch {
                copyError = error
            }
        }

        if let err = coordError ?? copyError {
            showToast("Ошибка экспорта: \(err.localizedDescription)")
            return
        }

        let activity = UIActivityViewController(activityItems: [dstZip], applicationActivities: nil)
        activity.completionWithItemsHandler = { [weak self] _, completed, _, _ in
            if completed {
                self?.showToast("Сохранения экспортированы (\(zipName))")
            }
        }
        if let pop = activity.popoverPresentationController {
            pop.sourceView = sourceView
            pop.sourceRect = sourceView.bounds
        }
        present(activity, animated: true)
    }

    private func showImportSavesMenu(for entry: GameEntry, sourceView: UIView) {
        UIImpactFeedbackGenerator(style: .light).impactOccurred()
        let sheet = UIAlertController(
            title: "Импорт сохранений — \(entry.folderName)",
            message: "Выберите архив, папку или отдельные файлы сохранений.",
            preferredStyle: .actionSheet
        )
        sheet.addAction(UIAlertAction(title: "Импорт ZIP-архива (.zip)", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.pickerMode = .saveZip(entry)
            let picker = UIDocumentPickerViewController(forOpeningContentTypes: [.zip], asCopy: true)
            picker.delegate = self
            picker.allowsMultipleSelection = false
            self.present(picker, animated: true)
        })
        sheet.addAction(UIAlertAction(title: "Импорт папки сохранений", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.pickerMode = .saveFolder(entry)
            // Note: asCopy MUST NOT be true for .folder.
            let picker = UIDocumentPickerViewController(forOpeningContentTypes: [.folder])
            picker.delegate = self
            picker.allowsMultipleSelection = false
            self.present(picker, animated: true)
        })
        sheet.addAction(UIAlertAction(title: "Импорт файлов (.asd / .rsm / .json)", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.pickerMode = .saveFiles(entry)
            let picker = UIDocumentPickerViewController(forOpeningContentTypes: [.item], asCopy: true)
            picker.delegate = self
            picker.allowsMultipleSelection = true
            self.present(picker, animated: true)
        })
        sheet.addAction(UIAlertAction(title: "Отмена", style: .cancel))
        if let pop = sheet.popoverPresentationController {
            pop.sourceView = sourceView
            pop.sourceRect = sourceView.bounds
        }
        present(sheet, animated: true)
    }

    private func flattenSingleWrapperFolderIfNeeded(in dir: URL, matching name: String) {
        let fm = FileManager.default
        guard let items = try? fm.contentsOfDirectory(at: dir, includingPropertiesForKeys: [.isDirectoryKey], options: [.skipsHiddenFiles]),
              items.count == 1 else {
            return
        }
        let only = items[0]
        let isDir = (try? only.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) ?? false
        guard isDir else { return }
        let lower = only.lastPathComponent.lowercased()
        if lower == name.lowercased() || lower == "savedata" || lower == "saves" {
            if let children = try? fm.contentsOfDirectory(at: only, includingPropertiesForKeys: nil) {
                for child in children {
                    let target = dir.appendingPathComponent(child.lastPathComponent)
                    try? fm.removeItem(at: target)
                    try? fm.moveItem(at: child, to: target)
                }
            }
            try? fm.removeItem(at: only)
        }
    }

    func documentPicker(_ controller: UIDocumentPickerViewController, didPickDocumentsAt urls: [URL]) {
        guard let firstURL = urls.first else { return }
        let fm = FileManager.default

        switch pickerMode {
        case .gameFolder:
            let folderName = firstURL.lastPathComponent
            let dst = documentsURL().appendingPathComponent(folderName)
            showProgress("Копирование «\(folderName)»…")
            DispatchQueue.global(qos: .userInitiated).async { [weak self] in
                let scoped = firstURL.startAccessingSecurityScopedResource()
                defer { if scoped { firstURL.stopAccessingSecurityScopedResource() } }
                var copyErr: Error?
                do {
                    if fm.fileExists(atPath: dst.path) { try fm.removeItem(at: dst) }
                    try fm.copyItem(at: firstURL, to: dst)
                } catch {
                    copyErr = error
                }
                DispatchQueue.main.async {
                    self?.hideProgress {
                        if let err = copyErr {
                            self?.showToast("Ошибка импорта: \(err.localizedDescription)")
                        } else {
                            self?.reloadGames()
                            self?.showToast("Игра добавлена: \(folderName)")
                        }
                    }
                }
            }

        case .saveZip(let entry):
            let scoped = firstURL.startAccessingSecurityScopedResource()
            defer { if scoped { firstURL.stopAccessingSecurityScopedResource() } }
            let tempExtract = fm.temporaryDirectory.appendingPathComponent("xsystem4_unzip_\(UUID().uuidString)")
            defer { try? fm.removeItem(at: tempExtract) }
            let ok = xsystem4_ios_unzip_to_dir(firstURL.path, tempExtract.path)
            guard ok else {
                showToast("Не удалось распаковать ZIP-архив")
                return
            }
            flattenSingleWrapperFolderIfNeeded(in: tempExtract, matching: entry.folderName)
            let saveDir = saveDirURL(for: entry.folderName)
            do {
                try fm.createDirectory(at: saveDir, withIntermediateDirectories: true)
                let items = try fm.contentsOfDirectory(at: tempExtract, includingPropertiesForKeys: nil)
                for item in items {
                    let target = saveDir.appendingPathComponent(item.lastPathComponent)
                    if fm.fileExists(atPath: target.path) { try fm.removeItem(at: target) }
                    try fm.moveItem(at: item, to: target)
                }
                reloadGames()
                showToast("Сохранения восстановлены: \(entry.folderName)")
            } catch {
                showToast("Ошибка восстановления: \(error.localizedDescription)")
            }

        case .saveFolder(let entry):
            let scoped = firstURL.startAccessingSecurityScopedResource()
            defer { if scoped { firstURL.stopAccessingSecurityScopedResource() } }
            let saveDir = saveDirURL(for: entry.folderName)
            do {
                try fm.createDirectory(at: saveDir, withIntermediateDirectories: true)
                let items = try fm.contentsOfDirectory(at: firstURL, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles])
                for item in items {
                    let target = saveDir.appendingPathComponent(item.lastPathComponent)
                    if fm.fileExists(atPath: target.path) { try fm.removeItem(at: target) }
                    try fm.copyItem(at: item, to: target)
                }
                flattenSingleWrapperFolderIfNeeded(in: saveDir, matching: entry.folderName)
                reloadGames()
                showToast("Папка сохранений импортирована")
            } catch {
                showToast("Ошибка импорта: \(error.localizedDescription)")
            }

        case .saveFiles(let entry):
            let saveDir = saveDirURL(for: entry.folderName)
            do {
                try fm.createDirectory(at: saveDir, withIntermediateDirectories: true)
                var copied = 0
                for src in urls {
                    let scoped = src.startAccessingSecurityScopedResource()
                    defer { if scoped { src.stopAccessingSecurityScopedResource() } }
                    let target = saveDir.appendingPathComponent(src.lastPathComponent)
                    if fm.fileExists(atPath: target.path) { try fm.removeItem(at: target) }
                    try fm.copyItem(at: src, to: target)
                    copied += 1
                }
                reloadGames()
                showToast("Импортировано файлов: \(copied)")
            } catch {
                showToast("Ошибка импорта: \(error.localizedDescription)")
            }
        }
    }

    func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        games.count
    }

    func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let cell = tableView.dequeueReusableCell(withIdentifier: GameCardCell.reuseId, for: indexPath) as! GameCardCell
        let entry = games[indexPath.row]
        let saveText: String
        if entry.saveFileCount > 0 {
            let kb = max(1, Int((entry.saveBytes + 1023) / 1024))
            saveText = "Сохранений: \(entry.saveFileCount) • \(kb) КБ"
        } else {
            saveText = "Сохранений пока нет"
        }
        cell.configure(
            title: entry.title,
            folder: entry.folderName,
            saveSummary: saveText,
            onPlay: { [weak self] in self?.launchGame(entry) },
            onExport: { [weak self] btn in self?.exportSaves(for: entry, sourceView: btn) },
            onImport: { [weak self] btn in self?.showImportSavesMenu(for: entry, sourceView: btn) }
        )
        return cell
    }
}

private final class GameCardCell: UITableViewCell {
    static let reuseId = "GameCardCell"

    private let card = UIView()
    private let iconBox = UIView()
    private let iconView = UIImageView(image: UIImage(systemName: "gamecontroller.fill"))
    private let titleLabel = UILabel()
    private let folderLabel = UILabel()
    private let saveBadge = UILabel()
    private let playBtn = UIButton(type: .system)
    private let exportBtn = UIButton(type: .system)
    private let importBtn = UIButton(type: .system)

    private var onPlay: (() -> Void)?
    private var onExport: ((UIView) -> Void)?
    private var onImport: ((UIView) -> Void)?

    override init(style: UITableViewCell.CellStyle, reuseIdentifier: String?) {
        super.init(style: style, reuseIdentifier: reuseIdentifier)
        backgroundColor = .clear
        contentView.backgroundColor = .clear
        selectionStyle = .none

        card.translatesAutoresizingMaskIntoConstraints = false
        card.backgroundColor = UIColor(red: 24/255, green: 29/255, blue: 39/255, alpha: 1.0)
        card.layer.cornerRadius = 16
        card.layer.borderWidth = 1
        card.layer.borderColor = UIColor.white.withAlphaComponent(0.08).cgColor
        contentView.addSubview(card)

        iconBox.translatesAutoresizingMaskIntoConstraints = false
        iconBox.backgroundColor = UIColor(red: 59/255, green: 130/255, blue: 246/255, alpha: 0.20)
        iconBox.layer.cornerRadius = 12
        iconBox.layer.borderWidth = 1
        iconBox.layer.borderColor = UIColor(red: 59/255, green: 130/255, blue: 246/255, alpha: 0.45).cgColor
        iconView.tintColor = UIColor(red: 96/255, green: 165/255, blue: 250/255, alpha: 1.0)
        iconView.contentMode = .scaleAspectFit
        iconView.translatesAutoresizingMaskIntoConstraints = false
        iconBox.addSubview(iconView)

        titleLabel.textColor = .white
        titleLabel.font = .systemFont(ofSize: 16, weight: .bold)

        folderLabel.textColor = UIColor.white.withAlphaComponent(0.6)
        folderLabel.font = .systemFont(ofSize: 12, weight: .medium)

        saveBadge.textColor = UIColor(red: 147/255, green: 197/255, blue: 253/255, alpha: 1.0)
        saveBadge.font = .systemFont(ofSize: 12, weight: .semibold)

        stylePill(playBtn, title: "Играть", icon: "play.fill",
                  bg: UIColor(red: 59/255, green: 130/255, blue: 246/255, alpha: 1.0), fg: .white)
        stylePill(exportBtn, title: "Экспорт", icon: "square.and.arrow.up",
                  bg: UIColor.white.withAlphaComponent(0.08), fg: .white)
        stylePill(importBtn, title: "Импорт", icon: "square.and.arrow.down",
                  bg: UIColor.white.withAlphaComponent(0.08), fg: .white)

        playBtn.addTarget(self, action: #selector(handlePlay), for: .touchUpInside)
        exportBtn.addTarget(self, action: #selector(handleExport), for: .touchUpInside)
        importBtn.addTarget(self, action: #selector(handleImport), for: .touchUpInside)

        let infoStack = UIStackView(arrangedSubviews: [titleLabel, folderLabel, saveBadge])
        infoStack.axis = .vertical
        infoStack.spacing = 2

        let topRow = UIStackView(arrangedSubviews: [iconBox, infoStack])
        topRow.axis = .horizontal
        topRow.alignment = .center
        topRow.spacing = 12

        let actionRow = UIStackView(arrangedSubviews: [playBtn, exportBtn, importBtn])
        actionRow.axis = .horizontal
        actionRow.spacing = 8
        actionRow.distribution = .fillEqually

        let mainStack = UIStackView(arrangedSubviews: [topRow, actionRow])
        mainStack.axis = .vertical
        mainStack.spacing = 12
        mainStack.translatesAutoresizingMaskIntoConstraints = false
        card.addSubview(mainStack)

        NSLayoutConstraint.activate([
            card.topAnchor.constraint(equalTo: contentView.topAnchor, constant: 5),
            card.bottomAnchor.constraint(equalTo: contentView.bottomAnchor, constant: -5),
            card.leadingAnchor.constraint(equalTo: contentView.leadingAnchor, constant: 16),
            card.trailingAnchor.constraint(equalTo: contentView.trailingAnchor, constant: -16),

            iconBox.widthAnchor.constraint(equalToConstant: 46),
            iconBox.heightAnchor.constraint(equalToConstant: 46),
            iconView.centerXAnchor.constraint(equalTo: iconBox.centerXAnchor),
            iconView.centerYAnchor.constraint(equalTo: iconBox.centerYAnchor),
            iconView.widthAnchor.constraint(equalToConstant: 24),
            iconView.heightAnchor.constraint(equalToConstant: 24),

            playBtn.heightAnchor.constraint(equalToConstant: 36),
            exportBtn.heightAnchor.constraint(equalToConstant: 36),
            importBtn.heightAnchor.constraint(equalToConstant: 36),

            mainStack.topAnchor.constraint(equalTo: card.topAnchor, constant: 14),
            mainStack.bottomAnchor.constraint(equalTo: card.bottomAnchor, constant: -14),
            mainStack.leadingAnchor.constraint(equalTo: card.leadingAnchor, constant: 14),
            mainStack.trailingAnchor.constraint(equalTo: card.trailingAnchor, constant: -14),
        ])
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    private func stylePill(_ btn: UIButton, title: String, icon: String, bg: UIColor, fg: UIColor) {
        btn.setTitle(" \(title)", for: .normal)
        btn.setImage(UIImage(systemName: icon), for: .normal)
        btn.tintColor = fg
        btn.setTitleColor(fg, for: .normal)
        btn.backgroundColor = bg
        btn.titleLabel?.font = .systemFont(ofSize: 13, weight: .semibold)
        btn.layer.cornerRadius = 11
        btn.layer.borderWidth = 1
        btn.layer.borderColor = UIColor.white.withAlphaComponent(0.10).cgColor
    }

    func configure(
        title: String,
        folder: String,
        saveSummary: String,
        onPlay: @escaping () -> Void,
        onExport: @escaping (UIView) -> Void,
        onImport: @escaping (UIView) -> Void
    ) {
        titleLabel.text = title
        folderLabel.text = "Папка: \(folder)"
        saveBadge.text = "💾 \(saveSummary)"
        self.onPlay = onPlay
        self.onExport = onExport
        self.onImport = onImport
    }

    @objc private func handlePlay() { onPlay?() }
    @objc private func handleExport() { onExport?(exportBtn) }
    @objc private func handleImport() { onImport?(importBtn) }
}
