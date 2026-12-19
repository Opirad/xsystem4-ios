import UIKit

@objc(GameOverlayView)
final class GameOverlayView: UIView {
    // SDL2 scancodes
    private static let scancodeReturn = 40
    private static let scancodeRight = 79
    private static let scancodeLeft = 80
    private static let scancodeDown = 81
    private static let scancodeUp = 82
    private static let scancodeA = 4
    private static let scancodeLCtrl = 224

    private let prefs = UserDefaults.standard
    private let padContainer = UIView()
    private let dpadGroup = UIView()
    private let rightGroup = UIView()
    private let topRightBar = UIStackView()
    private let editBanner = UILabel()
    private let haptics = UIImpactFeedbackGenerator(style: .light)

    private var editMode = false
    private var skipActive = false
    private var skipTimer: Timer?
    private var skipButton: UIButton?
    private var toggleButton: UIButton?

    private var scalePercent: Int = 100
    private var alphaPercent: Int = 85

    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = .clear
        isMultipleTouchEnabled = true
        haptics.prepare()

        scalePercent = max(70, min(180, prefs.object(forKey: "pad_scale_percent") as? Int ?? 100))
        alphaPercent = max(20, min(100, prefs.object(forKey: "pad_alpha_percent") as? Int ?? 85))

        setupLayout()
        applyTransformAndAlpha()
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
        let hit = super.hitTest(point, with: event)
        if hit === self || hit === padContainer {
            return nil
        }
        return hit
    }

    private func makeGlassButton(
        title: String? = nil,
        systemImage: String? = nil,
        width: CGFloat,
        height: CGFloat,
        cornerRadius: CGFloat = 14,
        fontSize: CGFloat = 14
    ) -> UIButton {
        let btn = UIButton(type: .custom)
        if let title = title {
            btn.setTitle(title, for: .normal)
            btn.setTitleColor(UIColor.white.withAlphaComponent(0.95), for: .normal)
            btn.titleLabel?.font = .systemFont(ofSize: fontSize, weight: .semibold)
        }
        if let systemImage = systemImage {
            let cfg = UIImage.SymbolConfiguration(pointSize: fontSize, weight: .semibold)
            btn.setImage(UIImage(systemName: systemImage, withConfiguration: cfg), for: .normal)
            btn.tintColor = UIColor.white.withAlphaComponent(0.95)
        }
        btn.backgroundColor = UIColor(red: 18/255, green: 22/255, blue: 32/255, alpha: 0.42)
        btn.layer.cornerRadius = cornerRadius
        btn.layer.borderWidth = 1.0
        btn.layer.borderColor = UIColor.white.withAlphaComponent(0.28).cgColor
        btn.layer.shadowColor = UIColor.black.cgColor
        btn.layer.shadowOpacity = 0.35
        btn.layer.shadowRadius = 6
        btn.layer.shadowOffset = CGSize(width: 0, height: 2)
        btn.clipsToBounds = false

        let blur = UIVisualEffectView(effect: UIBlurEffect(style: .systemUltraThinMaterialDark))
        blur.isUserInteractionEnabled = false
        blur.translatesAutoresizingMaskIntoConstraints = false
        blur.layer.cornerRadius = cornerRadius
        blur.clipsToBounds = true
        btn.insertSubview(blur, at: 0)
        if let iv = btn.imageView {
            btn.bringSubviewToFront(iv)
        }
        if let lbl = btn.titleLabel {
            btn.bringSubviewToFront(lbl)
        }

        btn.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([
            btn.widthAnchor.constraint(equalToConstant: width),
            btn.heightAnchor.constraint(equalToConstant: height),
            blur.topAnchor.constraint(equalTo: btn.topAnchor),
            blur.bottomAnchor.constraint(equalTo: btn.bottomAnchor),
            blur.leadingAnchor.constraint(equalTo: btn.leadingAnchor),
            blur.trailingAnchor.constraint(equalTo: btn.trailingAnchor),
        ])
        return btn
    }

    private func bindKeyButton(_ btn: UIButton, scancode: Int) {
        btn.addAction(UIAction { [weak self, weak btn] _ in
            guard let self = self, !self.editMode else { return }
            self.haptics.impactOccurred()
            btn?.transform = CGAffineTransform(scaleX: 0.94, y: 0.94)
            btn?.alpha = 1.0
            xsystem4_ios_send_key(Int32(scancode), true)
        }, for: .touchDown)
        let release: (UIAction) -> Void = { [weak self, weak btn] _ in
            guard let self = self, !self.editMode else { return }
            btn?.transform = .identity
            btn?.alpha = 0.90
            xsystem4_ios_send_key(Int32(scancode), false)
        }
        btn.addAction(UIAction(handler: release), for: [.touchUpInside, .touchUpOutside, .touchCancel])
        btn.alpha = 0.90
    }

    private func setupLayout() {
        padContainer.translatesAutoresizingMaskIntoConstraints = false
        addSubview(padContainer)
        NSLayoutConstraint.activate([
            padContainer.topAnchor.constraint(equalTo: topAnchor),
            padContainer.leadingAnchor.constraint(equalTo: leadingAnchor),
            padContainer.trailingAnchor.constraint(equalTo: trailingAnchor),
            padContainer.bottomAnchor.constraint(equalTo: bottomAnchor),
        ])

        // Left D-Pad (rounded tactile cross)
        dpadGroup.translatesAutoresizingMaskIntoConstraints = false
        dpadGroup.layer.cornerRadius = 18
        padContainer.addSubview(dpadGroup)

        let up = makeGlassButton(systemImage: "chevron.up", width: 54, height: 54, cornerRadius: 27, fontSize: 18)
        let left = makeGlassButton(systemImage: "chevron.left", width: 54, height: 54, cornerRadius: 27, fontSize: 18)
        let right = makeGlassButton(systemImage: "chevron.right", width: 54, height: 54, cornerRadius: 27, fontSize: 18)
        let down = makeGlassButton(systemImage: "chevron.down", width: 54, height: 54, cornerRadius: 27, fontSize: 18)
        bindKeyButton(up, scancode: Self.scancodeUp)
        bindKeyButton(left, scancode: Self.scancodeLeft)
        bindKeyButton(right, scancode: Self.scancodeRight)
        bindKeyButton(down, scancode: Self.scancodeDown)

        [up, left, right, down].forEach { dpadGroup.addSubview($0) }
        NSLayoutConstraint.activate([
            up.topAnchor.constraint(equalTo: dpadGroup.topAnchor, constant: 4),
            up.centerXAnchor.constraint(equalTo: dpadGroup.centerXAnchor),
            left.topAnchor.constraint(equalTo: up.bottomAnchor, constant: 4),
            left.leadingAnchor.constraint(equalTo: dpadGroup.leadingAnchor, constant: 4),
            right.topAnchor.constraint(equalTo: up.bottomAnchor, constant: 4),
            right.leadingAnchor.constraint(equalTo: left.trailingAnchor, constant: 54 + 8),
            right.trailingAnchor.constraint(equalTo: dpadGroup.trailingAnchor, constant: -4),
            down.topAnchor.constraint(equalTo: left.bottomAnchor, constant: 4),
            down.centerXAnchor.constraint(equalTo: dpadGroup.centerXAnchor),
            down.bottomAnchor.constraint(equalTo: dpadGroup.bottomAnchor, constant: -4),
        ])

        dpadGroup.addGestureRecognizer(UIPanGestureRecognizer(target: self, action: #selector(handleDrag(_:))))
        NSLayoutConstraint.activate([
            dpadGroup.leadingAnchor.constraint(equalTo: padContainer.safeAreaLayoutGuide.leadingAnchor, constant: 10),
            dpadGroup.centerYAnchor.constraint(equalTo: padContainer.centerYAnchor, constant: 20),
        ])

        // Right action stack (polished pills)
        rightGroup.translatesAutoresizingMaskIntoConstraints = false
        rightGroup.layer.cornerRadius = 18
        padContainer.addSubview(rightGroup)

        let stack = UIStackView()
        stack.axis = .vertical
        stack.spacing = 7
        stack.alignment = .trailing
        stack.translatesAutoresizingMaskIntoConstraints = false
        rightGroup.addSubview(stack)
        NSLayoutConstraint.activate([
            stack.topAnchor.constraint(equalTo: rightGroup.topAnchor, constant: 4),
            stack.leadingAnchor.constraint(equalTo: rightGroup.leadingAnchor, constant: 4),
            stack.trailingAnchor.constraint(equalTo: rightGroup.trailingAnchor, constant: -4),
            stack.bottomAnchor.constraint(equalTo: rightGroup.bottomAnchor, constant: -4),
        ])

        let okBtn = makeGlassButton(title: "OK", width: 80, height: 48, cornerRadius: 15, fontSize: 15)
        okBtn.layer.borderColor = UIColor(red: 96/255, green: 165/255, blue: 250/255, alpha: 0.65).cgColor
        bindKeyButton(okBtn, scancode: Self.scancodeReturn)

        let backBtn = makeGlassButton(title: "Назад", width: 80, height: 46, cornerRadius: 15, fontSize: 13)
        backBtn.alpha = 0.90
        backBtn.addAction(UIAction { [weak self, weak backBtn] _ in
            guard let self = self, !self.editMode else { return }
            self.haptics.impactOccurred()
            UIView.animate(withDuration: 0.08, animations: {
                backBtn?.transform = CGAffineTransform(scaleX: 0.94, y: 0.94)
            }) { _ in
                UIView.animate(withDuration: 0.1) { backBtn?.transform = .identity }
            }
            xsystem4_ios_send_right_click()
        }, for: .touchUpInside)

        let logBtn = makeGlassButton(title: "Лог", width: 80, height: 44, cornerRadius: 14, fontSize: 13)
        logBtn.alpha = 0.90
        logBtn.addAction(UIAction { [weak self] _ in
            guard let self = self, !self.editMode else { return }
            self.haptics.impactOccurred()
            xsystem4_ios_send_wheel(1)
        }, for: .touchUpInside)

        let autoBtn = makeGlassButton(title: "Авто", width: 80, height: 44, cornerRadius: 14, fontSize: 13)
        bindKeyButton(autoBtn, scancode: Self.scancodeA)

        let skipBtn = makeGlassButton(title: "Скип", width: 80, height: 44, cornerRadius: 14, fontSize: 13)
        skipBtn.alpha = 0.90
        skipBtn.addAction(UIAction { [weak self] _ in self?.startSkip() }, for: .touchDown)
        skipBtn.addAction(UIAction { [weak self] _ in self?.stopSkip() }, for: [.touchUpInside, .touchUpOutside, .touchCancel])
        skipButton = skipBtn

        [okBtn, backBtn, logBtn, autoBtn, skipBtn].forEach { stack.addArrangedSubview($0) }

        rightGroup.addGestureRecognizer(UIPanGestureRecognizer(target: self, action: #selector(handleDrag(_:))))
        NSLayoutConstraint.activate([
            rightGroup.trailingAnchor.constraint(equalTo: padContainer.safeAreaLayoutGuide.trailingAnchor, constant: -10),
            rightGroup.centerYAnchor.constraint(equalTo: padContainer.centerYAnchor, constant: 20),
        ])

        // Top-right compact glass toolbar
        topRightBar.axis = .horizontal
        topRightBar.spacing = 6
        topRightBar.translatesAutoresizingMaskIntoConstraints = false
        addSubview(topRightBar)

        let gearBtn = makeGlassButton(systemImage: "gearshape.fill", width: 40, height: 34, cornerRadius: 17, fontSize: 15)
        gearBtn.alpha = 0.82
        gearBtn.addAction(UIAction { [weak self] _ in
            self?.haptics.impactOccurred()
            self?.showSettingsSheet()
        }, for: .touchUpInside)

        let toggleBtn = makeGlassButton(systemImage: "eye.slash.fill", width: 44, height: 34, cornerRadius: 17, fontSize: 14)
        toggleBtn.alpha = 0.82
        toggleBtn.addAction(UIAction { [weak self, weak toggleBtn] _ in
            guard let self = self else { return }
            self.haptics.impactOccurred()
            self.padContainer.isHidden.toggle()
            let iconName = self.padContainer.isHidden ? "gamecontroller.fill" : "eye.slash.fill"
            let cfg = UIImage.SymbolConfiguration(pointSize: 14, weight: .semibold)
            toggleBtn?.setImage(UIImage(systemName: iconName, withConfiguration: cfg), for: .normal)
        }, for: .touchUpInside)
        toggleButton = toggleBtn

        topRightBar.addArrangedSubview(gearBtn)
        topRightBar.addArrangedSubview(toggleBtn)

        NSLayoutConstraint.activate([
            topRightBar.topAnchor.constraint(equalTo: safeAreaLayoutGuide.topAnchor, constant: 8),
            topRightBar.trailingAnchor.constraint(equalTo: safeAreaLayoutGuide.trailingAnchor, constant: -10),
        ])

        // Edit mode floating hint banner
        editBanner.translatesAutoresizingMaskIntoConstraints = false
        editBanner.text = "  Перетащите кнопки • Откройте ⚙ → Готово  "
        editBanner.textColor = .white
        editBanner.font = .systemFont(ofSize: 12, weight: .semibold)
        editBanner.backgroundColor = UIColor(red: 59/255, green: 130/255, blue: 246/255, alpha: 0.90)
        editBanner.layer.cornerRadius = 14
        editBanner.clipsToBounds = true
        editBanner.isHidden = true
        addSubview(editBanner)

        NSLayoutConstraint.activate([
            editBanner.topAnchor.constraint(equalTo: safeAreaLayoutGuide.topAnchor, constant: 10),
            editBanner.centerXAnchor.constraint(equalTo: centerXAnchor),
            editBanner.heightAnchor.constraint(equalToConstant: 28),
        ])
    }

    private func setEditMode(_ enabled: Bool) {
        editMode = enabled
        editBanner.isHidden = !enabled
        let borderW: CGFloat = enabled ? 1.5 : 0.0
        let borderC = UIColor(red: 96/255, green: 165/255, blue: 250/255, alpha: 0.9).cgColor
        dpadGroup.layer.borderWidth = borderW
        dpadGroup.layer.borderColor = borderC
        rightGroup.layer.borderWidth = borderW
        rightGroup.layer.borderColor = borderC
    }

    private func startSkip() {
        guard !editMode, !skipActive else { return }
        haptics.impactOccurred()
        skipActive = true
        skipButton?.alpha = 1.0
        skipButton?.backgroundColor = UIColor(red: 59/255, green: 130/255, blue: 246/255, alpha: 0.78)
        skipButton?.layer.borderColor = UIColor(red: 191/255, green: 219/255, blue: 254/255, alpha: 0.95).cgColor
        skipButton?.layer.shadowColor = UIColor(red: 59/255, green: 130/255, blue: 246/255, alpha: 1.0).cgColor
        skipButton?.layer.shadowOpacity = 0.85
        skipButton?.layer.shadowRadius = 12
        xsystem4_ios_send_key(Int32(Self.scancodeLCtrl), true)
        skipTimer?.invalidate()
        skipTimer = Timer.scheduledTimer(withTimeInterval: 0.06, repeats: true) { [weak self] _ in
            guard let self = self, self.skipActive else { return }
            xsystem4_ios_send_key(Int32(Self.scancodeLCtrl), true)
        }
    }

    private func stopSkip() {
        guard skipActive else { return }
        skipActive = false
        skipTimer?.invalidate()
        skipTimer = nil
        skipButton?.alpha = 0.90
        skipButton?.backgroundColor = UIColor(red: 18/255, green: 22/255, blue: 32/255, alpha: 0.42)
        skipButton?.layer.borderColor = UIColor.white.withAlphaComponent(0.28).cgColor
        skipButton?.layer.shadowColor = UIColor.black.cgColor
        skipButton?.layer.shadowOpacity = 0.35
        skipButton?.layer.shadowRadius = 6
        xsystem4_ios_send_key(Int32(Self.scancodeLCtrl), false)
    }

    private func applyTransformAndAlpha() {
        let s = CGFloat(scalePercent) / 100.0
        let dtx = CGFloat(prefs.double(forKey: "dpad_tx"))
        let dty = CGFloat(prefs.double(forKey: "dpad_ty"))
        let rtx = CGFloat(prefs.double(forKey: "right_tx"))
        let rty = CGFloat(prefs.double(forKey: "right_ty"))

        dpadGroup.transform = CGAffineTransform(translationX: dtx, y: dty).scaledBy(x: s, y: s)
        rightGroup.transform = CGAffineTransform(translationX: rtx, y: rty).scaledBy(x: s, y: s)
        padContainer.alpha = CGFloat(alphaPercent) / 100.0
    }

    @objc private func handleDrag(_ gesture: UIPanGestureRecognizer) {
        guard editMode, let target = gesture.view else { return }
        let delta = gesture.translation(in: padContainer)
        gesture.setTranslation(.zero, in: padContainer)
        let prefix = target === dpadGroup ? "dpad" : "right"
        let nx = prefs.double(forKey: "\(prefix)_tx") + Double(delta.x)
        let ny = prefs.double(forKey: "\(prefix)_ty") + Double(delta.y)
        prefs.set(nx, forKey: "\(prefix)_tx")
        prefs.set(ny, forKey: "\(prefix)_ty")
        applyTransformAndAlpha()
    }

    private func showSettingsSheet() {
        guard let vc = window?.rootViewController else { return }
        let alert = UIAlertController(title: "Настройки геймпада", message: nil, preferredStyle: .actionSheet)
        alert.addAction(UIAlertAction(title: editMode ? "Готово" : "Переместить кнопки", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.setEditMode(!self.editMode)
        })
        alert.addAction(UIAlertAction(title: "Размер +10% (\(scalePercent)%)", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.scalePercent = min(180, self.scalePercent + 10)
            self.prefs.set(self.scalePercent, forKey: "pad_scale_percent")
            self.applyTransformAndAlpha()
        })
        alert.addAction(UIAlertAction(title: "Размер -10% (\(scalePercent)%)", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.scalePercent = max(70, self.scalePercent - 10)
            self.prefs.set(self.scalePercent, forKey: "pad_scale_percent")
            self.applyTransformAndAlpha()
        })
        alert.addAction(UIAlertAction(title: "Прозрачность +15% (\(alphaPercent)%)", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.alphaPercent = min(100, self.alphaPercent + 15)
            self.prefs.set(self.alphaPercent, forKey: "pad_alpha_percent")
            self.applyTransformAndAlpha()
        })
        alert.addAction(UIAlertAction(title: "Прозрачность -15% (\(alphaPercent)%)", style: .default) { [weak self] _ in
            guard let self = self else { return }
            self.alphaPercent = max(20, self.alphaPercent - 15)
            self.prefs.set(self.alphaPercent, forKey: "pad_alpha_percent")
            self.applyTransformAndAlpha()
        })
        alert.addAction(UIAlertAction(title: "Сбросить расположение", style: .destructive) { [weak self] _ in
            guard let self = self else { return }
            self.scalePercent = 100
            self.alphaPercent = 85
            self.prefs.set(100, forKey: "pad_scale_percent")
            self.prefs.set(85, forKey: "pad_alpha_percent")
            self.prefs.set(0.0, forKey: "dpad_tx")
            self.prefs.set(0.0, forKey: "dpad_ty")
            self.prefs.set(0.0, forKey: "right_tx")
            self.prefs.set(0.0, forKey: "right_ty")
            self.setEditMode(false)
            self.applyTransformAndAlpha()
        })
        alert.addAction(UIAlertAction(title: "Отмена", style: .cancel))
        if let pop = alert.popoverPresentationController {
            pop.sourceView = topRightBar
            pop.sourceRect = topRightBar.bounds
        }
        vc.present(alert, animated: true)
    }
}
