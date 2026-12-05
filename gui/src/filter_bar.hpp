#pragma once

#include <QString>
#include <QWidget>

class QLabel;
class QLineEdit;
class QTimer;

namespace husmo::gui {

// Full-width bar with the BPF capture filter. It checks the expression while
// the user types and shows whether it is valid, without opening any
// interface.
class FilterBar : public QWidget {
    Q_OBJECT

public:
    enum class State {
        Empty,      // no filter: capture everything
        Valid,
        Invalid,
        Unchecked,  // Npcap is missing, so the filter cannot be compiled
    };

    explicit FilterBar(QWidget* parent = nullptr);

    [[nodiscard]] QString text() const;
    void setText(const QString& text);
    // Checks the current text now instead of after the typing pause.
    State validateNow();
    [[nodiscard]] State state() const noexcept { return state_; }
    // Npcap's explanation of the last error, in English; empty if valid.
    [[nodiscard]] QString errorText() const { return error_; }

    // The filter cannot change during a capture.
    void setEditable(bool editable);
    void focusEditor();

signals:
    // Enter pressed in the filter: a shortcut for Start.
    void submitted();

protected:
    void changeEvent(QEvent* event) override;

private:
    void validate();
    void showState();
    void retranslateUi();

    QLabel* icon_ = nullptr;
    QLineEdit* edit_ = nullptr;
    QLabel* message_ = nullptr;
    QTimer* pause_ = nullptr;
    State state_ = State::Empty;
    QString error_;
};

}  // namespace husmo::gui
