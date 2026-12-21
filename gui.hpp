#pragma once
// FraudShield - Qt 6 Widgets GUI using standard-library container types.
#include "backend.hpp"
#include "dbsync.hpp"
#include <QtWidgets>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace fsgui {

inline QPointF* mapFind(std::unordered_map<std::string, QPointF>& values, const std::string& key) {
    auto it = values.find(key);
    return it == values.end() ? nullptr : &it->second;
}

inline QString qs(const std::string& s) { return QString::fromStdString(s); }
inline QString moneyQ(double v) { return qs(fs::formatMoney(v)); }

inline QString buildAppStyleSheet() {
    return R"(
        QMainWindow, QDialog { background:#FFFFFF; color:#111111; font-family:"Segoe UI",sans-serif; font-size:13px; }
        QWidget#Sidebar, QWidget#TopBar { background:#F3F4F6; border:1px solid #111111; }
        QFrame#Card, QFrame#KpiCard { background:#FFFFFF; border:1px solid #111111; border-radius:14px; }
        QLabel { color:#111111; background:transparent; }
        QLabel#Muted { color:#404040; font-size:12px; }
        QLabel#SectionTitle { color:#111111; font-size:15px; font-weight:600; }
        QLabel#PageTitle { color:#000000; font-size:18px; font-weight:700; }
        QPushButton { background:#F3F4F6; color:#111111; border:1px solid #111111; border-radius:9px; padding:8px 14px; font-weight:500; }
        QPushButton:hover { background:#E5E7EB; }
        QPushButton:disabled { background:#F3F4F6; color:#737373; border-color:#A3A3A3; }
        QPushButton#NavBtn { background:transparent; color:#262626; border:none; border-radius:8px; padding:10px 13px; text-align:left; }
        QPushButton#NavBtn:hover { background:#E5E7EB; color:#000000; }
        QPushButton#NavBtn[active="true"] { background:#111111; color:#FFFFFF; font-weight:600; }
        QPushButton#PrimaryBtn { background:#111111; color:#FFFFFF; border:1px solid #000000; font-weight:600; }
        QPushButton#PrimaryBtn:hover { background:#333333; }
        QPushButton#DangerBtn { background:#DC2626; color:#FFF; border:1px solid #EF4444; font-weight:600; }
        QPushButton#WarnBtn { background:#D97706; color:#FFF; border:1px solid #F59E0B; font-weight:600; }
        QPushButton#SuccessBtn { background:#059669; color:#FFF; border:1px solid #10B981; font-weight:600; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox { background:#FFFFFF; color:#111111; border:1px solid #404040; border-radius:6px; padding:6px 9px; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border:2px solid #000000; }
        QComboBox QAbstractItemView { background:#FFFFFF; color:#111111; selection-background-color:#D1D5DB; selection-color:#000000; }
        QTableWidget { background:#FFFFFF; alternate-background-color:#F3F4F6; color:#111111; gridline-color:#A3A3A3; border:1px solid #111111; border-radius:8px; selection-background-color:#D1D5DB; selection-color:#000000; }
        QHeaderView::section { background:#E5E7EB; color:#111111; font-weight:600; font-size:12px; padding:7px; border:none; border-right:1px solid #A3A3A3; border-bottom:1px solid #737373; }
        QTabWidget::pane { border:1px solid #111111; border-radius:8px; background:#FFFFFF; top:-1px; }
        QTabBar::tab { background:#E5E7EB; color:#262626; padding:8px 16px; border:1px solid #737373; border-top-left-radius:6px; border-top-right-radius:6px; margin-right:4px; }
        QTabBar::tab:selected { background:#FFFFFF; color:#000000; font-weight:600; }
        QProgressBar { background:#F3F4F6; border:1px solid #737373; border-radius:5px; height:10px; color:transparent; }
        QScrollArea { border:none; background:transparent; }
        QScrollBar:vertical { background:#F3F4F6; width:12px; margin:0; }
        QScrollBar::handle:vertical { background:#737373; border-radius:5px; min-height:28px; margin:2px; }
        QScrollBar::handle:vertical:hover { background:#111111; }
        QScrollBar:horizontal { background:#F3F4F6; height:12px; margin:0; }
        QScrollBar::handle:horizontal { background:#737373; border-radius:5px; min-width:28px; margin:2px; }
        QScrollBar::handle:horizontal:hover { background:#111111; }
        QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
        QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
        QCheckBox { color:#111111; spacing:7px; background:transparent; }
        QCheckBox::indicator { width:15px; height:15px; border:1px solid #404040; border-radius:4px; background:#FFFFFF; }
        QCheckBox::indicator:checked { background:#111111; border-color:#000000; }
        QWidget#ScrollBody { background:#FFFFFF; }
        QStatusBar { background:#F3F4F6; color:#262626; border-top:1px solid #737373; }
    )";
}

// Interactive Network Graph Canvas (Circular Transfer edges drawn in bright RED)
class NetworkGraphWidget : public QWidget {
    Q_OBJECT
    struct VNode { std::string id, name, riskLevel = "LOW"; int score = 0; bool frozen = false, vis = true; double x = 0, y = 0, vx = 0, vy = 0; };
    struct VEdge { int u = -1, v = -1; double amount = 0; bool isCycle = false; };
    const fs::FraudEngine* engine_ = nullptr;
    std::vector<VNode> nodes_; std::vector<VEdge> edges_;
    std::unordered_map<std::string, int> idToIdx_; std::unordered_map<std::string, QPointF> savedPos_;
    bool suspOnly_ = false, showAmt_ = false, panning_ = false, needFit_ = true;
    std::string selId_, hovId_; double zoom_ = 1.0; QPointF pan_{0, 0}, lastMouse_; int dragIdx_ = -1;

    QPointF toScreen(double wx, double wy) const { return {width() * 0.5 + pan_.x() + wx * zoom_, height() * 0.5 + pan_.y() + wy * zoom_}; }
    QPointF toWorld(const QPointF& sp) const { return {(sp.x() - width() * 0.5 - pan_.x()) / zoom_, (sp.y() - height() * 0.5 - pan_.y()) / zoom_}; }
    int hitNode(const QPointF& sp) const {
        for (size_t i = nodes_.size(); i > 0; --i) if (nodes_[i - 1].vis) {
            const VNode& node = nodes_[i - 1];
            QPointF c = toScreen(node.x, node.y);
            double r = (node.riskLevel == "HIGH" ? 24.0 : 20.0) * std::max(0.75, zoom_), dx = sp.x() - c.x(), dy = sp.y() - c.y();
            if (dx * dx + dy * dy <= r * r) return static_cast<int>(i - 1);
        }
        return -1;
    }
public:
    explicit NetworkGraphWidget(QWidget* p = nullptr) : QWidget(p) { setMouseTracking(true); setMinimumHeight(380); setCursor(Qt::OpenHandCursor); }
    void setEngine(const fs::FraudEngine* e) { engine_ = e; rebuildFromEngine(false); }
    void setSuspiciousOnly(bool b) { suspOnly_ = b; rebuildFromEngine(false); }
    void setShowAmounts(bool b) { showAmt_ = b; update(); }
    void setSelectedAccount(const std::string& id) { selId_ = id; update(); }
    void zoomBy(double f) { zoom_ = std::max(0.35, std::min(2.8, zoom_ * f)); update(); }
    void fitNow() {
        double mnx = 1e9, mny = 1e9, mxx = -1e9, mxy = -1e9; int c = 0;
        for (int i = 0; i < nodes_.size(); ++i) if (nodes_[i].vis) { ++c; mnx = std::min(mnx, nodes_[i].x); mxx = std::max(mxx, nodes_[i].x); mny = std::min(mny, nodes_[i].y); mxy = std::max(mxy, nodes_[i].y); }
        if (!c) { zoom_ = 1.0; pan_ = {0, 0}; return; }
        double bw = mxx - mnx + 130.0, bh = mxy - mny + 200.0;
        zoom_ = std::max(0.35, std::min(1.4, std::min(width() / bw, height() / bh))); pan_ = QPointF(-(mnx + mxx) * 0.5 * zoom_, -(mny + mxy) * 0.5 * zoom_ - 22.0);
    }
    void resetView() { needFit_ = true; update(); }
    void applyCircularLayout() {
        int vc = 0; for (int i = 0; i < nodes_.size(); ++i) if (nodes_[i].vis) ++vc; if (!vc) return;
        double rad = std::max(155.0, vc * 17.5);
        for (int i = 0, k = 0; i < nodes_.size(); ++i) if (nodes_[i].vis) {
            double ang = (6.28318530718 * k++) / vc - 1.5707963;
            nodes_[i].x = rad * std::cos(ang); nodes_[i].y = rad * std::sin(ang); savedPos_.insert_or_assign(nodes_[i].id, QPointF(nodes_[i].x, nodes_[i].y));
        }
        needFit_ = true; update();
    }
    void runForceRelaxation(int iters = 100) {
        int n = static_cast<int>(nodes_.size()); if (n <= 1) return;
        for (int it = 0; it < iters; ++it) {
            for (int i = 0; i < n; ++i) nodes_[i].vx = nodes_[i].vy = 0;
            for (int i = 0; i < n; ++i) if (nodes_[i].vis) for (int j = i + 1; j < n; ++j) if (nodes_[j].vis) {
                double dx = nodes_[j].x - nodes_[i].x, dy = nodes_[j].y - nodes_[i].y, d2 = dx * dx + dy * dy + 0.01, d = std::sqrt(d2), f = 27000.0 / d2;
                nodes_[i].vx -= f * dx / d; nodes_[i].vy -= f * dy / d; nodes_[j].vx += f * dx / d; nodes_[j].vy += f * dy / d;
            }
            for (int e = 0; e < edges_.size(); ++e) {
                int u = edges_[e].u, v = edges_[e].v; if (!nodes_[u].vis || !nodes_[v].vis) continue;
                double dx = nodes_[v].x - nodes_[u].x, dy = nodes_[v].y - nodes_[u].y, d = std::sqrt(dx * dx + dy * dy) + 0.01, f = 0.035 * (d - 155.0);
                nodes_[u].vx += f * dx / d; nodes_[u].vy += f * dy / d; nodes_[v].vx -= f * dx / d; nodes_[v].vy -= f * dy / d;
            }
            for (int i = 0; i < n; ++i) if (nodes_[i].vis) {
                nodes_[i].vx -= nodes_[i].x * 0.018; nodes_[i].vy -= nodes_[i].y * 0.018;
                double s = std::sqrt(nodes_[i].vx * nodes_[i].vx + nodes_[i].vy * nodes_[i].vy);
                if (s > 18.0) { nodes_[i].vx = nodes_[i].vx / s * 18.0; nodes_[i].vy = nodes_[i].vy / s * 18.0; }
                nodes_[i].x += nodes_[i].vx; nodes_[i].y += nodes_[i].vy; savedPos_.insert_or_assign(nodes_[i].id, QPointF(nodes_[i].x, nodes_[i].y));
            }
        }
        needFit_ = true; update();
    }
    void rebuildFromEngine(bool fresh) {
        if (fresh) savedPos_.clear(); nodes_.clear(); edges_.clear(); idToIdx_.clear(); if (!engine_) { update(); return; }
        std::vector<fs::Account> accs = engine_->getRankedAccounts(false); std::vector<fs::GraphEdge> allE = engine_->graph().allEdges();
        std::unordered_map<std::string, bool> visSet(accs.size() * 2 + 7);
        for (int i = 0; i < accs.size(); ++i) if (!suspOnly_ || accs[i].riskScore > 0) visSet.insert_or_assign(accs[i].id, true);
        if (suspOnly_) for (int e = 0; e < allE.size(); ++e) {
            const fs::Account* fa = engine_->findAccount(allE[e].fromId), * ta = engine_->findAccount(allE[e].toId);
            if ((fa && fa->riskScore > 0) || (ta && ta->riskScore > 0)) { visSet.insert_or_assign(allE[e].fromId, true); visSet.insert_or_assign(allE[e].toId, true); }
        }
        int vc = 0;
        for (int i = 0; i < accs.size(); ++i) {
            VNode vn{accs[i].id, accs[i].name, accs[i].riskLevel, accs[i].riskScore, accs[i].isFrozen, visSet.find(accs[i].id) != visSet.end(), 0, 0, 0, 0};
            if (vn.vis) ++vc; idToIdx_.insert_or_assign(vn.id, static_cast<int>(nodes_.size())); nodes_.push_back(vn);
        }
        bool needLay = false; double rad = std::max(155.0, vc * 17.5);
        for (int i = 0, k = 0; i < nodes_.size(); ++i) {
            if (const QPointF* p = mapFind(savedPos_, nodes_[i].id); p && !fresh) { nodes_[i].x = p->x(); nodes_[i].y = p->y(); }
            else { needLay = true; double ang = (6.28318530718 * k) / std::max(1, vc) - 1.5707963; nodes_[i].x = rad * std::cos(ang); nodes_[i].y = rad * std::sin(ang); savedPos_.insert_or_assign(nodes_[i].id, QPointF(nodes_[i].x, nodes_[i].y)); }
            if (nodes_[i].vis) ++k;
        }
        std::unordered_map<std::string, int> pairIdx(allE.size() * 2 + 7);
        for (int i = 0; i < allE.size(); ++i) {
            const int* u = fs::mapFind(idToIdx_, allE[i].fromId), * v = fs::mapFind(idToIdx_, allE[i].toId);
            if (!u || !v || !nodes_[*u].vis || !nodes_[*v].vis) continue;
            std::string key = allE[i].fromId + "->" + allE[i].toId;
            if (int* ex = fs::mapFind(pairIdx, key)) { edges_[*ex].amount += allE[i].amount; if (allE[i].isCycleEdge) edges_[*ex].isCycle = true; }
            else { pairIdx.insert_or_assign(key, static_cast<int>(edges_.size())); edges_.push_back(VEdge{*u, *v, allE[i].amount, allE[i].isCycleEdge}); }
        }
        if (needLay) needFit_ = true; if (needLay && vc > 1) runForceRelaxation(90); else update();
    }
signals:
    void accountSelected(const QString& accountId);
protected:
    void paintEvent(QPaintEvent*) override {
        if (needFit_ && width() > 200) { fitNow(); needFit_ = false; }
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing, true); p.fillRect(rect(), QColor("#FFFFFF"));
        p.setPen(QPen(QColor("#17133A"), 1));
        for (int x = 0; x < width(); x += 36) p.drawLine(x, 0, x, height()); for (int y = 0; y < height(); y += 36) p.drawLine(0, y, width(), y);
        if (nodes_.empty()) { p.setPen(QColor("#404040")); p.drawText(rect(), Qt::AlignCenter, "No accounts loaded."); return; }
        auto hasRev = [&](int u, int v) { for (int i = 0; i < edges_.size(); ++i) if (edges_[i].u == v && edges_[i].v == u) return true; return false; };
        int nHi = 0; if (!selId_.empty()) for (int i = 0; i < edges_.size(); ++i) if (nodes_[edges_[i].u].id == selId_ || nodes_[edges_[i].v].id == selId_) ++nHi;
        for (int pass = 0; pass < 3; ++pass) for (int i = 0; i < edges_.size(); ++i) {
            const VEdge& e = edges_[i]; if (!nodes_[e.u].vis || !nodes_[e.v].vis) continue;
            bool hi = !selId_.empty() && (nodes_[e.u].id == selId_ || nodes_[e.v].id == selId_), dim = !selId_.empty() && !hi;
            if ((hi ? 2 : (e.isCycle ? 1 : 0)) != pass) continue;
            QPointF p1 = toScreen(nodes_[e.u].x, nodes_[e.u].y), p2 = toScreen(nodes_[e.v].x, nodes_[e.v].y);
            double dx = p2.x() - p1.x(), dy = p2.y() - p1.y(), d = std::sqrt(dx * dx + dy * dy); if (d < 1.0) continue;
            double ux = dx / d, uy = dy / d, r1 = (nodes_[e.u].riskLevel == "HIGH" ? 24.0 : 20.0) * std::max(0.75, zoom_), r2 = (nodes_[e.v].riskLevel == "HIGH" ? 24.0 : 20.0) * std::max(0.75, zoom_);
            bool crv = hasRev(e.u, e.v); double off = crv ? 22.0 * std::max(0.7, zoom_) : 0.0;
            QPointF mid((p1.x() + p2.x()) * 0.5 - uy * off, (p1.y() + p2.y()) * 0.5 + ux * off), sp(p1.x() + ux * r1, p1.y() + uy * r1);
            QPointF dv = crv ? (p2 - mid) : QPointF(dx, dy); double dl = std::sqrt(dv.x() * dv.x() + dv.y() * dv.y()); if (dl < 1.0) continue;
            double ax = dv.x() / dl, ay = dv.y() / dl; QPointF ep(p2.x() - ax * (r2 + 3.0), p2.y() - ay * (r2 + 3.0));
            auto drawE = [&](const QPen& pen) { p.setPen(pen); if (crv) { QPainterPath gp; gp.moveTo(sp); gp.quadTo(mid, ep); p.drawPath(gp); } else p.drawLine(sp, ep); };
            if (hi) { drawE(QPen(QColor(56, 189, 248, 70), 7.0)); drawE(QPen(QColor("#38BDF8"), 2.8)); }
            else if (e.isCycle) { drawE(QPen(QColor(239, 68, 68, dim ? 25 : 70), 6.0)); drawE(QPen(dim ? QColor(239, 68, 68, 90) : QColor("#EF4444"), 2.4)); }
            else drawE(QPen(dim ? QColor(124, 118, 168, 45) : QColor(124, 118, 168, 135), 1.3));
            double as = e.isCycle ? 9.0 : 7.0; QPolygonF ah;
            ah << ep << QPointF(ep.x() - ax * as + ay * as * 0.5, ep.y() - ay * as - ax * as * 0.5) << QPointF(ep.x() - ax * as - ay * as * 0.5, ep.y() - ay * as + ax * as * 0.5);
            p.setBrush(hi ? QColor("#38BDF8") : (e.isCycle ? (dim ? QColor(239, 68, 68, 90) : QColor("#EF4444")) : (dim ? QColor(124, 118, 168, 70) : QColor("#7C76A8")))); p.setPen(Qt::NoPen); p.drawPolygon(ah); p.setBrush(Qt::NoBrush);
            if (showAmt_ || (hi && nHi <= 6 && zoom_ >= 0.85)) {
                QPointF lp = crv ? QPointF((sp.x() + 2 * mid.x() + ep.x()) * 0.25, (sp.y() + 2 * mid.y() + ep.y()) * 0.25) : QPointF((sp.x() + ep.x()) * 0.5, (sp.y() + ep.y()) * 0.5);
                p.setFont(QFont("Segoe UI", 8, QFont::DemiBold)); QString txt = moneyQ(e.amount); QRect br = p.fontMetrics().boundingRect(txt).adjusted(-4, -2, 4, 2); br.moveCenter(lp.toPoint());
                p.setBrush(QColor("#FFFFFF")); p.setPen(QPen(hi ? QColor("#111111") : (e.isCycle ? QColor("#EF4444") : QColor("#737373")), 1)); p.drawRoundedRect(br, 4, 4);
                p.setPen(hi ? QColor("#111111") : (e.isCycle ? QColor("#B91C1C") : QColor("#262626"))); p.drawText(br, Qt::AlignCenter, txt); p.setBrush(Qt::NoBrush);
            }
        }
        for (int i = 0; i < nodes_.size(); ++i) if (nodes_[i].vis) {
            const VNode& n = nodes_[i]; QPointF c = toScreen(n.x, n.y);
            bool isNb = selId_.empty() || n.id == selId_;
            if (!isNb) for (int k = 0; k < edges_.size(); ++k) if ((edges_[k].u == i && nodes_[edges_[k].v].id == selId_) || (edges_[k].v == i && nodes_[edges_[k].u].id == selId_)) { isNb = true; break; }
            p.setOpacity(isNb ? 1.0 : 0.3); double r = (n.riskLevel == "HIGH" ? 23.0 : 19.0) * std::max(0.75, zoom_);
            QColor fc = n.riskLevel == "HIGH" ? QColor("#FEE2E2") : (n.riskLevel == "MEDIUM" ? QColor("#FEF3C7") : QColor("#DCFCE7"));
            QColor rc = n.riskLevel == "HIGH" ? QColor("#EF4444") : (n.riskLevel == "MEDIUM" ? QColor("#F59E0B") : QColor("#10B981"));
            bool sel = (n.id == selId_);
            if (sel || n.id == hovId_ || n.riskLevel == "HIGH") { p.setBrush(sel ? QColor(17,17,17,35) : QColor(239,68,68,35)); p.setPen(Qt::NoPen); p.drawEllipse(c, r + 6, r + 6); }
            p.setBrush(fc); p.setPen(QPen(sel ? QColor("#111111") : rc, sel ? 3.0 : 2.0)); p.drawEllipse(c, r, r);
            p.setPen(QColor("#111111")); p.setFont(QFont("Segoe UI", 9, QFont::Bold)); p.drawText(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), Qt::AlignCenter, QString::number(n.score));
            p.setFont(QFont("Segoe UI", 8, QFont::DemiBold)); p.setPen(n.frozen ? QColor("#B91C1C") : QColor("#111111"));
            p.drawText(QRectF(c.x() - 60, c.y() + r + 3, 120, 16), Qt::AlignCenter, qs(n.id) + (n.frozen ? " [FRZ]" : ""));
        }
        p.setOpacity(1.0);
        p.setBrush(QColor("#FFFFFF")); p.setPen(QPen(QColor("#111111"), 1)); p.drawRoundedRect(12, height() - 40, 450, 26, 6, 6);
        auto dot = [&](int x, QColor col, QString t) { p.setBrush(col); p.setPen(Qt::NoPen); p.drawEllipse(x, height() - 32, 10, 10); p.setPen(QColor("#111111")); p.setFont(QFont("Segoe UI", 8)); p.drawText(x + 14, height() - 23, t); };
        dot(22, "#EF4444", "High (>70)"); dot(112, "#F59E0B", "Med (40-70)"); dot(212, "#10B981", "Low (<40)");
        p.setPen(QPen(QColor("#EF4444"), 2.5)); p.drawLine(298, height() - 27, 320, height() - 27); p.setPen(QColor("#FCA5A5")); p.drawText(326, height() - 23, "Circular Fraud");
    }
    void mousePressEvent(QMouseEvent* e) override {
        lastMouse_ = e->position();
        if (e->button() == Qt::LeftButton) {
            if (int h = hitNode(e->position()); h >= 0) { dragIdx_ = h; selId_ = nodes_[h].id; setCursor(Qt::ClosedHandCursor); emit accountSelected(qs(selId_)); update(); }
            else { panning_ = true; setCursor(Qt::ClosedHandCursor); }
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        QPointF cur = e->position(), d = cur - lastMouse_; lastMouse_ = cur;
        if (dragIdx_ >= 0) { QPointF w = toWorld(cur); nodes_[dragIdx_].x = w.x(); nodes_[dragIdx_].y = w.y(); savedPos_.insert_or_assign(nodes_[dragIdx_].id, w); update(); }
        else if (panning_) { pan_ += d; update(); }
        else { int h = hitNode(cur); std::string id = h >= 0 ? nodes_[h].id : ""; if (id != hovId_) { hovId_ = id; setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::OpenHandCursor); setToolTip(h >= 0 ? qs(nodes_[h].id + " - " + nodes_[h].name + " (" + std::to_string(nodes_[h].score) + "/100)") : ""); update(); } }
    }
    void mouseReleaseEvent(QMouseEvent*) override { dragIdx_ = -1; panning_ = false; setCursor(hovId_.empty() ? Qt::OpenHandCursor : Qt::PointingHandCursor); }
    void wheelEvent(QWheelEvent* e) override { zoomBy(e->angleDelta().y() > 0 ? 1.12 : 0.89); }
};

class AccountDialog : public QDialog {
    Q_OBJECT
    QLineEdit *idE_, *nameE_, *phE_, *addrE_, *devE_; QDoubleSpinBox* balS_; QCheckBox* frzC_;
public:
    AccountDialog(const fs::Account* ex, QWidget* p = nullptr) : QDialog(p) {
        setWindowTitle(ex ? "Update Account" : "Add Account"); setMinimumWidth(380);
        auto* lay = new QVBoxLayout(this); auto* f = new QFormLayout();
        idE_ = new QLineEdit(); nameE_ = new QLineEdit(); phE_ = new QLineEdit(); addrE_ = new QLineEdit(); devE_ = new QLineEdit();
        balS_ = new QDoubleSpinBox(); balS_->setRange(0, 1e9); balS_->setPrefix("Rs. "); balS_->setValue(100000); frzC_ = new QCheckBox("Frozen Account");
        if (ex) { idE_->setText(qs(ex->id)); idE_->setReadOnly(true); nameE_->setText(qs(ex->name)); phE_->setText(qs(ex->phone)); addrE_->setText(qs(ex->address)); devE_->setText(qs(ex->deviceId)); balS_->setValue(ex->balance); frzC_->setChecked(ex->isFrozen); }
        f->addRow("Account ID:", idE_); f->addRow("Name:", nameE_); f->addRow("Phone:", phE_); f->addRow("Address:", addrE_); f->addRow("Device ID:", devE_); f->addRow("Balance:", balS_); f->addRow("", frzC_);
        lay->addLayout(f);
        auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); bb->button(QDialogButtonBox::Ok)->setObjectName("PrimaryBtn");
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept); connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject); lay->addWidget(bb);
    }
    fs::Account result() const { fs::Account a; a.id = idE_->text().trimmed().toStdString(); a.name = nameE_->text().trimmed().toStdString(); a.phone = phE_->text().trimmed().toStdString(); a.address = addrE_->text().trimmed().toStdString(); a.deviceId = devE_->text().trimmed().toStdString(); a.balance = balS_->value(); a.isFrozen = frzC_->isChecked(); return a; }
};

class TestRunnerDialog : public QDialog {
    Q_OBJECT
public:
    explicit TestRunnerDialog(QWidget* p = nullptr) : QDialog(p) {
        setWindowTitle("FraudShield Automated Tests"); resize(700, 400);
        auto* lay = new QVBoxLayout(this); std::vector<fs::TestResult> rs = fs::FraudEngine::runAllUnitTests();
        int pass = 0; for (int i = 0; i < rs.size(); ++i) if (rs[i].passed) ++pass;
        auto* hdr = new QLabel(QString("Verification Complete: %1 / %2 Passed").arg(pass).arg(rs.size()));
        hdr->setObjectName("PageTitle"); hdr->setStyleSheet(pass == rs.size() ? "color:#34D399;" : "color:#F87171;"); lay->addWidget(hdr);
        auto* tbl = new QTableWidget(static_cast<int>(rs.size()), 3); tbl->setHorizontalHeaderLabels({"Test Suite", "Status", "Details"});
        tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch); tbl->verticalHeader()->setVisible(false); tbl->setEditTriggers(QAbstractItemView::NoEditTriggers); tbl->setAlternatingRowColors(true);
        for (int i = 0; i < rs.size(); ++i) {
            tbl->setItem(i, 0, new QTableWidgetItem(qs(rs[i].name)));
            auto* st = new QTableWidgetItem(rs[i].passed ? "PASS" : "FAIL"); st->setTextAlignment(Qt::AlignCenter); st->setForeground(rs[i].passed ? QColor("#34D399") : QColor("#EF4444"));
            tbl->setItem(i, 1, st); tbl->setItem(i, 2, new QTableWidgetItem(qs(rs[i].message)));
        }
        lay->addWidget(tbl); auto* ok = new QPushButton("Close"); ok->setObjectName("PrimaryBtn"); connect(ok, &QPushButton::clicked, this, &QDialog::accept); lay->addWidget(ok, 0, Qt::AlignRight);
    }
};

class FraudShieldWindow : public QMainWindow {
    Q_OBJECT
    fs::FraudEngine engine_; std::string dataDir_ = "data", selId_;
    QStackedWidget* pages_ = nullptr; std::vector<QPushButton*> navBtns_;
    QLabel *topTitle_ = nullptr, *topPill_ = nullptr, *kpiAcc_ = nullptr, *kpiSusp_ = nullptr, *kpiHigh_ = nullptr, *kpiAlert_ = nullptr, *kpiFrozen_ = nullptr, *distLbl_ = nullptr, *guideScore_ = nullptr, *inspConn_ = nullptr;
    std::vector<QLabel*> guideLbls_;
    NetworkGraphWidget* graph_ = nullptr;
    QLabel *inspName_ = nullptr, *inspBadge_ = nullptr, *inspMeta_ = nullptr, *inspFlags_ = nullptr, *inspWin_ = nullptr, *accHint_ = nullptr;
    QProgressBar* inspBar_ = nullptr; QPushButton* inspFrzBtn_ = nullptr;
    QLineEdit *accSearch_ = nullptr, *txIdIn_ = nullptr, *txTimeIn_ = nullptr, *txSearch_ = nullptr, *alertNote_ = nullptr;
    QComboBox *accFilter_ = nullptr, *txFromIn_ = nullptr, *txToIn_ = nullptr;
    QCheckBox *accSuspOnly_ = nullptr, *txFlagOnly_ = nullptr;
    QDoubleSpinBox *txAmtIn_ = nullptr, *cfgLim_ = nullptr;
    QSpinBox *cfgStruct_ = nullptr, *cfgFanOut_ = nullptr, *cfgFanIn_ = nullptr, *cfgPtsCyc_ = nullptr, *cfgPtsFan_ = nullptr, *cfgPtsStr_ = nullptr, *cfgPtsLnk_ = nullptr, *cfgHigh_ = nullptr;
    QLabel *txFb_ = nullptr, *qStats_ = nullptr, *actHdr_ = nullptr, *actSev_ = nullptr, *actMeta_ = nullptr, *actDet_ = nullptr;
    QPushButton *btnConf_ = nullptr, *btnEsc_ = nullptr, *btnDism_ = nullptr, *btnUndo_ = nullptr;
    QTableWidget *accTbl_ = nullptr, *txTbl_ = nullptr, *patTbl_ = nullptr, *lnkTbl_ = nullptr, *rnkTbl_ = nullptr, *pqTbl_ = nullptr, *revTbl_ = nullptr;

    QFrame* makeCard(const QString& t = "") {
        auto* f = new QFrame(); f->setObjectName("Card"); auto* l = new QVBoxLayout(f); l->setContentsMargins(14, 12, 14, 12); l->setSpacing(8);
        if (!t.isEmpty()) { auto* lb = new QLabel(t); lb->setObjectName("SectionTitle"); l->addWidget(lb); }
        return f;
    }
    QFrame* makeKpi(const QString& t, const QString& sub, const QString& hex, QLabel*& outV) {
        auto* c = new QFrame(); c->setObjectName("KpiCard"); c->setStyleSheet(QString("QFrame#KpiCard{background:#FFFFFF;border:1px solid #111111;border-left:4px solid %1;border-radius:10px;}").arg(hex));
        auto* l = new QVBoxLayout(c); l->setContentsMargins(14, 10, 14, 10); l->setSpacing(2);
        auto* tl = new QLabel(t); tl->setObjectName("Muted"); outV = new QLabel("0"); outV->setStyleSheet("font-size:22px;font-weight:700;color:#111111;");
        auto* sl = new QLabel(sub); sl->setStyleSheet("font-size:11px;color:#404040;"); l->addWidget(tl); l->addWidget(outV); l->addWidget(sl); return c;
    }
    QTableWidget* makeTable(const QStringList& h) {
        auto* t = new QTableWidget(0, h.size()); t->setHorizontalHeaderLabels(h); t->verticalHeader()->setVisible(false);
        t->setSelectionBehavior(QAbstractItemView::SelectRows); t->setSelectionMode(QAbstractItemView::SingleSelection);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers); t->setAlternatingRowColors(true); t->horizontalHeader()->setStretchLastSection(true); return t;
    }
    void setRow(QTableWidget* t, const QStringList& cols, int colorCol = -1, QColor col = QColor(), bool redRow = false) {
        int r = t->rowCount(); t->insertRow(r);
        for (int c = 0; c < cols.size(); ++c) {
            auto* it = new QTableWidgetItem(cols[c]);
            if (c == colorCol) it->setForeground(col);
            if (redRow) it->setBackground(QColor(127, 29, 29, 55));
            t->setItem(r, c, it);
        }
    }
    QColor tierCol(const std::string& lv) const { return lv == "HIGH" ? QColor("#EF4444") : (lv == "MEDIUM" ? QColor("#F59E0B") : QColor("#10B981")); }
    void switchPage(int idx, const QString& title) {
        pages_->setCurrentIndex(idx); topTitle_->setText(title);
        for (int i = 0; i < navBtns_.size(); ++i) { navBtns_[i]->setProperty("active", i == idx ? "true" : "false"); navBtns_[i]->style()->unpolish(navBtns_[i]); navBtns_[i]->style()->polish(navBtns_[i]); }
    }

    void buildUI() {
        auto* cw = new QWidget(this); setCentralWidget(cw); auto* root = new QHBoxLayout(cw); root->setContentsMargins(0,0,0,0); root->setSpacing(0);
        auto* side = new QWidget(); side->setObjectName("Sidebar"); side->setFixedWidth(220);
        auto* sl = new QVBoxLayout(side); sl->setContentsMargins(12, 16, 12, 14); sl->setSpacing(5);
        auto* bt = new QLabel("🛡  FraudShield"); bt->setStyleSheet("font-size:21px;font-weight:800;color:#111111;");
        auto* bs = new QLabel("Fraud Detection & Risk Alert Center"); bs->setStyleSheet("font-size:11px;color:#38BDF8;font-weight:600;margin-bottom:8px;");
        sl->addWidget(bt); sl->addWidget(bs);
        const char* navs[7][2] = {
            {"🛰  Network & Dashboard", "Network Overview & Risk Dashboard"}, {"👤  Accounts Manager", "Account Profiles (unordered_map O(1) avg)"},
            {"💸  Transactions & Entry", "Transaction Ledger & Live Entry"}, {"🔎  Pattern & Risk Analysis", "Patterns, Clusters & Heap Ranking"},
            {"🚨  Alert Investigation Desk", "Alert Queue (FIFO) & Undo Stack"}, {"⚙  Storage, Config & Tests", "Storage, Thresholds & Complexity"},
            {"📘  How Fraud Is Detected", "Detection Rules, Thresholds & Risk Scoring"}
        };
        for (int i = 0; i < 7; ++i) {
            auto* b = new QPushButton(QString::fromUtf8(navs[i][0]).replace("&", "&&")); b->setObjectName("NavBtn"); b->setCursor(Qt::PointingHandCursor);
            QString tt = navs[i][1]; connect(b, &QPushButton::clicked, this, [this, i, tt]() { switchPage(i, tt); });
            sl->addWidget(b); navBtns_.push_back(b);
        }
        sl->addStretch();
        auto* dCard = makeCard("Quick Actions");
        auto* bDemo = new QPushButton("Load Demo Dataset"); bDemo->setObjectName("PrimaryBtn"); connect(bDemo, &QPushButton::clicked, this, &FraudShieldWindow::onLoadDemo);
        auto* bTst = new QPushButton("Run Unit Tests"); connect(bTst, &QPushButton::clicked, this, [this]() { TestRunnerDialog(this).exec(); });
        dCard->layout()->addWidget(bDemo); dCard->layout()->addWidget(bTst); sl->addWidget(dCard);
        auto* ftr = new QLabel("C++17 | Custom Structures\nBSCS-III | Air University"); ftr->setStyleSheet("font-size:11px;color:#404040;"); sl->addWidget(ftr);
        root->addWidget(side);

        auto* rc = new QWidget(); auto* rl = new QVBoxLayout(rc); rl->setContentsMargins(0,0,0,0); rl->setSpacing(0);
        auto* tb = new QWidget(); tb->setObjectName("TopBar"); tb->setFixedHeight(52);
        auto* tl = new QHBoxLayout(tb); tl->setContentsMargins(18, 0, 18, 0);
        topTitle_ = new QLabel("Network Overview"); topTitle_->setObjectName("PageTitle");
        topPill_ = new QLabel("0 Accounts"); topPill_->setStyleSheet("background:#E5E7EB;color:#111111;border:1px solid #737373;border-radius:12px;padding:4px 11px;font-size:12px;font-weight:600;");
        auto* bSav = new QPushButton("Save All (.txt)"); connect(bSav, &QPushButton::clicked, this, &FraudShieldWindow::onSaveAll);
        auto* bExp = new QPushButton("Export Report"); bExp->setObjectName("SuccessBtn"); connect(bExp, &QPushButton::clicked, this, &FraudShieldWindow::onExportReport);
        tl->addWidget(topTitle_); tl->addStretch(); tl->addWidget(topPill_); tl->addWidget(bSav); tl->addWidget(bExp);
        rl->addWidget(tb); pages_ = new QStackedWidget();

        // Page 0: Network & Dashboard
        {
            auto* p = new QWidget(); auto* l = new QVBoxLayout(p); l->setContentsMargins(16,14,16,12); l->setSpacing(10);
            auto* kr = new QHBoxLayout(); kr->setSpacing(10);
            kr->addWidget(makeKpi("Monitored Accounts", "unordered_map O(1) avg", "#A78BFA", kpiAcc_));
            kr->addWidget(makeKpi("Suspicious Accounts", "Risk Score > 0", "#F59E0B", kpiSusp_));
            kr->addWidget(makeKpi("High-Risk (>70)", "Critical Tier", "#EF4444", kpiHigh_));
            kr->addWidget(makeKpi("Pending Alerts", "FIFO Queue", "#06B6D4", kpiAlert_));
            kr->addWidget(makeKpi("Frozen Accounts", "Confirmed Fraud", "#A78BFA", kpiFrozen_));
            l->addLayout(kr);
            distLbl_ = new QLabel(); distLbl_->setTextFormat(Qt::RichText);
            distLbl_->setStyleSheet("padding:7px 14px;background:#FFFFFF;border:1px solid #111111;border-radius:10px;"); l->addWidget(distLbl_);
            auto* sp = new QSplitter(Qt::Horizontal);
            auto* gc = makeCard(); auto* gh = new QHBoxLayout();
            auto* gt = new QLabel("Live Transaction Network"); gt->setObjectName("SectionTitle");
            auto* cSusp = new QCheckBox("Suspicious && Neighbors"); auto* cAmt = new QCheckBox("Amounts");
            auto* bFrc = new QPushButton("Auto Layout"); auto* bCir = new QPushButton("Circle");
            auto* bZp = new QPushButton("+"); bZp->setFixedWidth(38); auto* bZm = new QPushButton("-"); bZm->setFixedWidth(38); auto* bRst = new QPushButton("Reset");
            gh->addWidget(gt); gh->addStretch(); gh->addWidget(cSusp); gh->addWidget(cAmt); gh->addWidget(bFrc); gh->addWidget(bCir); gh->addWidget(bZm); gh->addWidget(bZp); gh->addWidget(bRst);
            qobject_cast<QVBoxLayout*>(gc->layout())->addLayout(gh); graph_ = new NetworkGraphWidget(); gc->layout()->addWidget(graph_);
            connect(cSusp, &QCheckBox::toggled, graph_, &NetworkGraphWidget::setSuspiciousOnly); connect(cAmt, &QCheckBox::toggled, graph_, &NetworkGraphWidget::setShowAmounts);
            connect(bFrc, &QPushButton::clicked, this, [this]() { graph_->runForceRelaxation(110); }); connect(bCir, &QPushButton::clicked, graph_, &NetworkGraphWidget::applyCircularLayout);
            connect(bZp, &QPushButton::clicked, this, [this]() { graph_->zoomBy(1.18); }); connect(bZm, &QPushButton::clicked, this, [this]() { graph_->zoomBy(0.84); });
            connect(bRst, &QPushButton::clicked, graph_, &NetworkGraphWidget::resetView);
            connect(graph_, &NetworkGraphWidget::accountSelected, this, [this](const QString& id) { selId_ = id.toStdString(); refreshInspector(); });

            auto* ic = makeCard("Account Risk Inspector"); ic->setMinimumWidth(270); ic->setMaximumWidth(340);
            auto* il = qobject_cast<QVBoxLayout*>(ic->layout());
            inspName_ = new QLabel("Select a node"); inspName_->setStyleSheet("font-size:14px;font-weight:700;"); inspName_->setWordWrap(true);
            inspBadge_ = new QLabel("NONE"); inspBadge_->setAlignment(Qt::AlignCenter); inspBadge_->setMaximumWidth(135);
            inspBar_ = new QProgressBar(); inspBar_->setRange(0, 100);
            inspMeta_ = new QLabel("Click any node in the graph."); inspMeta_->setObjectName("Muted"); inspMeta_->setWordWrap(true);
            inspFlags_ = new QLabel("-"); inspFlags_->setWordWrap(true); inspFlags_->setStyleSheet("background:#F3F4F6;border:1px solid #737373;border-radius:6px;padding:9px;color:#111111;");
            inspWin_ = new QLabel("Deques: -"); inspWin_->setObjectName("Muted"); inspWin_->setWordWrap(true);
            inspConn_ = new QLabel("-"); inspConn_->setWordWrap(true); inspConn_->setStyleSheet("background:#F3F4F6;border:1px solid #737373;border-radius:6px;padding:9px;color:#111111;");
            inspFrzBtn_ = new QPushButton("Freeze / Unfreeze"); inspFrzBtn_->setEnabled(false); connect(inspFrzBtn_, &QPushButton::clicked, this, &FraudShieldWindow::onToggleFreeze);
            il->addWidget(inspName_); il->addWidget(inspBadge_); il->addWidget(inspBar_); il->addWidget(inspMeta_); il->addWidget(new QLabel("Risk Signals:")); il->addWidget(inspFlags_); il->addWidget(new QLabel("Money Flow:")); il->addWidget(inspConn_); il->addWidget(inspWin_); il->addStretch(); il->addWidget(inspFrzBtn_);
            sp->addWidget(gc); sp->addWidget(ic); sp->setStretchFactor(0, 3); sp->setStretchFactor(1, 1); l->addWidget(sp, 1); pages_->addWidget(p);
        }
        // Page 1: Accounts Manager
        {
            auto* p = new QWidget(); auto* l = new QVBoxLayout(p); l->setContentsMargins(16,14,16,12); l->setSpacing(10);
            auto* tc = makeCard(); auto* tb1 = new QHBoxLayout();
            accSearch_ = new QLineEdit(); accSearch_->setPlaceholderText("Search Account ID (O(1) Hash) or Name...");
            accFilter_ = new QComboBox(); accFilter_->addItems({"All Tiers", "HIGH (>70)", "MEDIUM (40-70)", "LOW (<40)"}); accSuspOnly_ = new QCheckBox("Suspicious Only");
            auto* bA = new QPushButton("+ Add"); bA->setObjectName("PrimaryBtn"); auto* bE = new QPushButton("Edit"); auto* bD = new QPushButton("Delete"); bD->setObjectName("DangerBtn");
            tb1->addWidget(accSearch_, 2); tb1->addWidget(accFilter_); tb1->addWidget(accSuspOnly_); tb1->addWidget(bA); tb1->addWidget(bE); tb1->addWidget(bD);
            qobject_cast<QVBoxLayout*>(tc->layout())->addLayout(tb1); accHint_ = new QLabel("Sorted with the custom MaxHeap."); accHint_->setObjectName("Muted"); tc->layout()->addWidget(accHint_); l->addWidget(tc);
            accTbl_ = makeTable({"ID", "Name", "Phone", "Address", "Device", "Balance", "Score", "Tier", "Status", "Signals"}); l->addWidget(accTbl_, 1);
            connect(accSearch_, &QLineEdit::textChanged, this, &FraudShieldWindow::refreshAccounts); connect(accFilter_, &QComboBox::currentIndexChanged, this, &FraudShieldWindow::refreshAccounts);
            connect(accSuspOnly_, &QCheckBox::toggled, this, &FraudShieldWindow::refreshAccounts); connect(bA, &QPushButton::clicked, this, &FraudShieldWindow::onAddAcc);
            connect(bE, &QPushButton::clicked, this, &FraudShieldWindow::onEditAcc); connect(bD, &QPushButton::clicked, this, &FraudShieldWindow::onDelAcc);
            connect(accTbl_, &QTableWidget::itemDoubleClicked, this, [this](QTableWidgetItem*) { onEditAcc(); }); pages_->addWidget(p);
        }
        // Page 2: Transactions & Entry
        {
            auto* p = new QWidget(); auto* l = new QHBoxLayout(p); l->setContentsMargins(16,14,16,12); l->setSpacing(12);
            auto* lc = new QWidget(); lc->setFixedWidth(335); auto* ll = new QVBoxLayout(lc); ll->setContentsMargins(0,0,0,0); ll->setSpacing(10);
            auto* ec = makeCard("New Live Transaction"); auto* fm = new QFormLayout();
            auto* idr = new QHBoxLayout(); txIdIn_ = new QLineEdit(); auto* bAid = new QPushButton("Auto"); bAid->setFixedWidth(64);
            connect(bAid, &QPushButton::clicked, this, [this]() { txIdIn_->setText(QString("TX-%1").arg(static_cast<qulonglong>(7001ULL + static_cast<qulonglong>(engine_.transactionCount())))); });
            idr->addWidget(txIdIn_); idr->addWidget(bAid);
            txFromIn_ = new QComboBox(); txFromIn_->setEditable(true); txToIn_ = new QComboBox(); txToIn_->setEditable(true);
            txAmtIn_ = new QDoubleSpinBox(); txAmtIn_->setRange(-1e6, 1e9); txAmtIn_->setPrefix("Rs. "); txAmtIn_->setValue(95000);
            auto* tsr = new QHBoxLayout(); txTimeIn_ = new QLineEdit(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
            auto* bNow = new QPushButton("Now"); bNow->setFixedWidth(64); connect(bNow, &QPushButton::clicked, this, [this]() { txTimeIn_->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")); });
            tsr->addWidget(txTimeIn_); tsr->addWidget(bNow);
            fm->addRow("Tx ID:", idr); fm->addRow("From:", txFromIn_); fm->addRow("To:", txToIn_); fm->addRow("Amount:", txAmtIn_); fm->addRow("Time:", tsr);
            qobject_cast<QVBoxLayout*>(ec->layout())->addLayout(fm);
            auto* bSub = new QPushButton("Process Transaction"); bSub->setObjectName("PrimaryBtn"); connect(bSub, &QPushButton::clicked, this, &FraudShieldWindow::onSubmitTx);
            txFb_ = new QLabel("Checks duplicates, unknown IDs, self-transfer, amount, date."); txFb_->setObjectName("Muted"); txFb_->setWordWrap(true);
            ec->layout()->addWidget(bSub); ec->layout()->addWidget(txFb_); ll->addWidget(ec);
            auto* bc = makeCard("Batch Import"); auto* bLd = new QPushButton("Load transactions.txt..."); connect(bLd, &QPushButton::clicked, this, &FraudShieldWindow::onLoadTxFile);
            bc->layout()->addWidget(bLd); ll->addWidget(bc); ll->addStretch();
            auto* rc2 = makeCard("Transaction Ledger"); auto* fr = new QHBoxLayout();
            txSearch_ = new QLineEdit(); txSearch_->setPlaceholderText("Filter by Tx or Account ID..."); txFlagOnly_ = new QCheckBox("Flagged Only");
            fr->addWidget(txSearch_, 1); fr->addWidget(txFlagOnly_); qobject_cast<QVBoxLayout*>(rc2->layout())->addLayout(fr);
            txTbl_ = makeTable({"Tx ID", "From", "To", "Amount", "Timestamp", "Cycle?", "Flags"}); qobject_cast<QVBoxLayout*>(rc2->layout())->addWidget(txTbl_, 1);
            connect(txSearch_, &QLineEdit::textChanged, this, &FraudShieldWindow::refreshTx); connect(txFlagOnly_, &QCheckBox::toggled, this, &FraudShieldWindow::refreshTx);
            l->addWidget(lc); l->addWidget(rc2, 1); pages_->addWidget(p);
        }
        // Page 3: Pattern & Risk Analysis
        {
            auto* p = new QWidget(); auto* l = new QVBoxLayout(p); l->setContentsMargins(16,14,16,12); auto* tabs = new QTabWidget();
            patTbl_ = makeTable({"ID", "Pattern", "Account", "Points", "Timestamp", "Evidence"});
            lnkTbl_ = makeTable({"Group", "Status", "Accounts", "Shared Attributes"});
            rnkTbl_ = makeTable({"Rank", "Account", "Name", "Score", "Tier", "Circular", "Fan", "Struct", "Linked", "Pass-Thru", "Receiver"});
            tabs->addTab(patTbl_, "Detected Patterns (DFS && deque)"); tabs->addTab(lnkTbl_, "Linked Clusters (unordered_map + DFS)"); tabs->addTab(rnkTbl_, "Risk Leaderboard (Custom MaxHeap)");
            l->addWidget(tabs); pages_->addWidget(p);
        }
        // Page 4: Alert Investigation Desk
        {
            auto* p = new QWidget(); auto* l = new QVBoxLayout(p); l->setContentsMargins(16,14,16,12); l->setSpacing(10);
            qStats_ = new QLabel("Pending: 0 | Undo Stack: 0"); qStats_->setStyleSheet("font-weight:600;color:#38BDF8;"); l->addWidget(qStats_);
            auto* sp = new QSplitter(Qt::Horizontal);
            auto* dc = makeCard("Active Alert (Oldest First — FIFO deque)"); auto* dl = qobject_cast<QVBoxLayout*>(dc->layout());
            auto* tr = new QHBoxLayout(); actHdr_ = new QLabel("No Pending Alerts"); actHdr_->setStyleSheet("font-size:16px;font-weight:700;");
            actSev_ = new QLabel("CLEAR"); actSev_->setAlignment(Qt::AlignCenter); actSev_->setFixedWidth(90); tr->addWidget(actHdr_); tr->addStretch(); tr->addWidget(actSev_); dl->addLayout(tr);
            actMeta_ = new QLabel("-"); actMeta_->setObjectName("Muted"); dl->addWidget(actMeta_);
            actDet_ = new QLabel("-"); actDet_->setWordWrap(true); actDet_->setMinimumHeight(80); actDet_->setStyleSheet("background:#F3F4F6;border:1px solid #737373;border-radius:8px;padding:12px;color:#111111;"); dl->addWidget(actDet_);
            alertNote_ = new QLineEdit(); alertNote_->setPlaceholderText("Investigator audit note..."); dl->addWidget(new QLabel("Audit Note:")); dl->addWidget(alertNote_);
            auto* bg = new QGridLayout();
            btnConf_ = new QPushButton("Confirm Fraud && Freeze"); btnConf_->setObjectName("DangerBtn"); btnEsc_ = new QPushButton("Escalate"); btnEsc_->setObjectName("WarnBtn");
            btnDism_ = new QPushButton("Dismiss False Positive"); btnDism_->setObjectName("SuccessBtn"); btnUndo_ = new QPushButton("Undo Last (Stack Pop)");
            bg->addWidget(btnConf_, 0, 0); bg->addWidget(btnEsc_, 0, 1); bg->addWidget(btnDism_, 1, 0); bg->addWidget(btnUndo_, 1, 1);
            dl->addLayout(bg); dl->addStretch();
            connect(btnConf_, &QPushButton::clicked, this, [this]() { handleReview("CONFIRMED_FRAUD"); });
            connect(btnEsc_, &QPushButton::clicked, this, [this]() { handleReview("ESCALATED"); });
            connect(btnDism_, &QPushButton::clicked, this, [this]() { handleReview("DISMISSED"); });
            connect(btnUndo_, &QPushButton::clicked, this, &FraudShieldWindow::onUndoReview);
            auto* rw = new QWidget(); auto* rvl = new QVBoxLayout(rw); rvl->setContentsMargins(0,0,0,0); rvl->setSpacing(10);
            auto* qc = makeCard("Pending Alerts (FIFO deque)"); pqTbl_ = makeTable({"Alert ID", "Account", "Pattern", "Severity", "Timestamp"}); qc->layout()->addWidget(pqTbl_);
            auto* hc = makeCard("Reviewed History (Undo Stack)"); revTbl_ = makeTable({"Alert ID", "Account", "Pattern", "Outcome", "Note"}); hc->layout()->addWidget(revTbl_);
            rvl->addWidget(qc, 1); rvl->addWidget(hc, 1); sp->addWidget(dc); sp->addWidget(rw); sp->setStretchFactor(0, 5); sp->setStretchFactor(1, 6);
            l->addWidget(sp, 1); pages_->addWidget(p);
        }
        // Page 5: Storage, Config & Big-O
        {
            auto* sc = new QScrollArea(); sc->setWidgetResizable(true); auto* w = new QWidget(); w->setObjectName("ScrollBody"); auto* l = new QVBoxLayout(w); l->setContentsMargins(16,14,16,12); l->setSpacing(12);
            auto* stc = makeCard("Plain-Text Storage (.txt) & Report Export"); auto* sb = new QHBoxLayout();
            auto* b1 = new QPushButton("Load accounts.txt"); auto* b2 = new QPushButton("Load transactions.txt"); auto* b3 = new QPushButton("Save All to data/"); b3->setObjectName("PrimaryBtn");
            auto* b4 = new QPushButton("Export Report (.txt)"); b4->setObjectName("SuccessBtn"); auto* b5 = new QPushButton("Clear Workspace"); b5->setObjectName("DangerBtn");
            sb->addWidget(b1); sb->addWidget(b2); sb->addWidget(b3); sb->addWidget(b4); sb->addWidget(b5); qobject_cast<QVBoxLayout*>(stc->layout())->addLayout(sb); l->addWidget(stc);
            connect(b1, &QPushButton::clicked, this, &FraudShieldWindow::onLoadAccFile); connect(b2, &QPushButton::clicked, this, &FraudShieldWindow::onLoadTxFile);
            connect(b3, &QPushButton::clicked, this, &FraudShieldWindow::onSaveAll); connect(b4, &QPushButton::clicked, this, &FraudShieldWindow::onExportReport);
            connect(b5, &QPushButton::clicked, this, [this]() { engine_.clearAllData(); selId_.clear(); refreshAll(true); });

            auto* dbc = makeCard("Database (Ubuntu server over Tailscale - fraudshield_db.txt)"); auto* db = new QHBoxLayout();
            auto* d1 = new QPushButton("Load from DB"); auto* d2 = new QPushButton("Save to DB"); d2->setObjectName("PrimaryBtn");
            db->addWidget(d1); db->addWidget(d2); db->addStretch(); qobject_cast<QVBoxLayout*>(dbc->layout())->addLayout(db); l->addWidget(dbc);
            connect(d1, &QPushButton::clicked, this, &FraudShieldWindow::onDbLoad); connect(d2, &QPushButton::clicked, this, &FraudShieldWindow::onDbSave);

            auto* cfc = makeCard("Risk Scoring & Thresholds (fraudshield_config.txt)"); auto* cg = new QGridLayout();
            auto mkSp = [](int lo, int hi) { auto* s = new QSpinBox(); s->setRange(lo, hi); return s; };
            cfgLim_ = new QDoubleSpinBox(); cfgLim_->setRange(1000, 1e7); cfgLim_->setPrefix("Rs. ");
            cfgStruct_ = mkSp(2, 20); cfgFanOut_ = mkSp(2, 100); cfgFanIn_ = mkSp(2, 100); cfgPtsCyc_ = mkSp(0, 100); cfgPtsFan_ = mkSp(0, 100); cfgPtsStr_ = mkSp(0, 100); cfgPtsLnk_ = mkSp(0, 100); cfgHigh_ = mkSp(20, 99);
            cg->addWidget(new QLabel("Reporting Limit:"),0,0); cg->addWidget(cfgLim_,0,1); cg->addWidget(new QLabel("Structuring Count:"),0,2); cg->addWidget(cfgStruct_,0,3);
            cg->addWidget(new QLabel("Fan-Out Threshold:"),1,0); cg->addWidget(cfgFanOut_,1,1); cg->addWidget(new QLabel("Fan-In Threshold:"),1,2); cg->addWidget(cfgFanIn_,1,3);
            cg->addWidget(new QLabel("Pts Circular:"),2,0); cg->addWidget(cfgPtsCyc_,2,1); cg->addWidget(new QLabel("Pts Fan-Out/In:"),2,2); cg->addWidget(cfgPtsFan_,2,3);
            cg->addWidget(new QLabel("Pts Structuring:"),3,0); cg->addWidget(cfgPtsStr_,3,1); cg->addWidget(new QLabel("Pts Linked Group:"),3,2); cg->addWidget(cfgPtsLnk_,3,3);
            cg->addWidget(new QLabel("HIGH Risk Cutoff (>):"),4,0); cg->addWidget(cfgHigh_,4,1);
            qobject_cast<QVBoxLayout*>(cfc->layout())->addLayout(cg);
            auto* bAp = new QPushButton("Apply && Save Config"); bAp->setObjectName("PrimaryBtn"); connect(bAp, &QPushButton::clicked, this, &FraudShieldWindow::onApplyConfig);
            qobject_cast<QVBoxLayout*>(cfc->layout())->addWidget(bAp, 0, Qt::AlignRight); l->addWidget(cfc);

            auto* boc = makeCard("Standard Containers & Two Custom Structures (Big-O Complexity)");
            auto* bot = makeTable({"Structure / Algorithm", "Role", "Big-O Cost"}); bot->setMinimumHeight(300); bot->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents); bot->horizontalHeader()->setStretchLastSection(true);
            const char* bo[7][3] = {
                {"Weighted Directed Graph", "Accounts=nodes, transactions=edges", "Add edge: O(1)"}, {"unordered_map", "Profiles & phone/address/device index", "Search: O(1) average"},
                {"deque", "1h & 24h sliding transaction windows", "Ends: O(1)"}, {"Custom MaxHeap", "Riskiest accounts first & ranking", "Insert/extract: O(log n)"},
                {"deque (FIFO)", "Investigator alert review line", "Ends: O(1)"}, {"Custom Stack + stack", "Undo history & DFS traversal", "Push/pop: O(1) amortized"},
                {"DFS Cycle & Linked Groups", "Circular loops & shared clusters", "O(V + E)"}
            };
            for (int i = 0; i < 7; ++i) setRow(bot, {bo[i][0], bo[i][1], bo[i][2]});
            boc->layout()->addWidget(bot); l->addWidget(boc); l->addStretch(); sc->setWidget(w); pages_->addWidget(sc);
        }

        // Page 6: How Fraud Is Detected (rules shown with LIVE thresholds from the config)
        {
            auto* sc = new QScrollArea(); sc->setWidgetResizable(true); auto* w = new QWidget(); w->setObjectName("ScrollBody"); auto* l = new QVBoxLayout(w); l->setContentsMargins(16,14,16,12); l->setSpacing(12);
            auto* ic = makeCard("Detection Pipeline (runs on every transaction)");
            auto* pl = new QLabel("<b>1</b> Validate input &nbsp;\u2192&nbsp; <b>2</b> Add edge to transaction graph &nbsp;\u2192&nbsp; <b>3</b> Sliding-window rules (Fan-Out, Fan-In, Structuring, Pass-Through) &nbsp;\u2192&nbsp; "
                                  "<b>4</b> Cycle search (DFS) &nbsp;\u2192&nbsp; <b>5</b> Linked-group clustering &nbsp;\u2192&nbsp; <b>6</b> Risk score + alert queue");
            pl->setTextFormat(Qt::RichText); pl->setWordWrap(true); ic->layout()->addWidget(pl); l->addWidget(ic);
            const char* names[6] = {"Circular Transfer", "Fan-Out Burst", "Fan-In Collection", "Structuring (Smurfing)", "Linked Group", "Rapid Pass-Through"};
            const char* cols[6] = {"#EF4444", "#F59E0B", "#F59E0B", "#22D3EE", "#A78BFA", "#10B981"};
            for (int i = 0; i < 6; ++i) {
                auto* c = makeCard(); c->setStyleSheet(QString("QFrame#Card{background:#FFFFFF;border:1px solid #111111;border-left:4px solid %1;border-radius:14px;}").arg(cols[i]));
                auto* t = new QLabel(names[i]); t->setObjectName("SectionTitle"); auto* d = new QLabel(); d->setTextFormat(Qt::RichText); d->setWordWrap(true);
                c->layout()->addWidget(t); c->layout()->addWidget(d); guideLbls_.push_back(d); l->addWidget(c);
            }
            auto* sCard = makeCard("Risk Score & Tiers"); guideScore_ = new QLabel(); guideScore_->setTextFormat(Qt::RichText); guideScore_->setWordWrap(true);
            sCard->layout()->addWidget(guideScore_); l->addWidget(sCard); l->addStretch(); sc->setWidget(w); pages_->addWidget(sc);
        }
        rl->addWidget(pages_); root->addWidget(rc); statusBar()->showMessage("FraudShield ready."); switchPage(0, "Network Overview & Risk Dashboard");
    }

    void updateGuide() {
        if (guideLbls_.size() < 6 || !guideScore_) return;
        const fs::FraudConfig& c = engine_.config();
        QString lo = moneyQ(c.reportingLimit * c.structuringMinPct / 100.0), hi = moneyQ(c.reportingLimit * c.structuringMaxPct / 100.0);
        guideLbls_[0]->setText(QString("<b>Idea:</b> money leaves an account and comes back to it through other accounts (A \u2192 B \u2192 C \u2192 A), a classic laundering loop.<br>"
            "<b>How:</b> when a new transaction U \u2192 V arrives, a DFS (using a Stack) starts at V and tries to reach U. If it can, a closed loop exists. Every transaction on the loop is marked red in the graph and ledger.<br>"
            "<b>Points:</b> +%1 &nbsp;|&nbsp; <b>Cost:</b> O(V + E)").arg(c.pointsCircular));
        guideLbls_[1]->setText(QString("<b>Idea:</b> one account suddenly pays many different accounts (mule distribution).<br>"
            "<b>How:</b> each sender keeps a std::deque of its last outgoing transactions. Old entries are popped from the front; the distinct receivers inside the window are counted with an unordered_map.<br>"
            "<b>Trigger now:</b> \u2265 %1 different receivers within %2 minutes. &nbsp;<b>Points:</b> +%3 (shared with Fan-In)").arg(c.fanOutThreshold).arg(c.fanWindowMinutes).arg(c.pointsFan));
        guideLbls_[2]->setText(QString("<b>Idea:</b> many different accounts pay one account in a short time (collection / mule account).<br>"
            "<b>How:</b> same sliding-window Deque, but on the incoming side of the receiver.<br>"
            "<b>Trigger now:</b> \u2265 %1 different senders within %2 minutes. &nbsp;<b>Points:</b> +%3 (shared with Fan-Out)").arg(c.fanInThreshold).arg(c.fanWindowMinutes).arg(c.pointsFan));
        guideLbls_[3]->setText(QString("<b>Idea:</b> splitting a large amount into several transfers just below the reporting limit to avoid detection.<br>"
            "<b>How:</b> a 24-hour Deque per sender; transfers whose amount lies between %1% and %2% of the reporting limit are counted.<br>"
            "<b>Trigger now:</b> \u2265 %3 transfers between %4 and %5 within %6 h (limit %7). &nbsp;<b>Points:</b> +%8")
            .arg(c.structuringMinPct, 0, 'f', 0).arg(c.structuringMaxPct, 0, 'f', 0).arg(c.structuringMinCount).arg(lo, hi).arg(c.structuringWindowHours).arg(moneyQ(c.reportingLimit)).arg(c.pointsStructuring));
        guideLbls_[4]->setText(QString("<b>Idea:</b> several \"different\" accounts are really one operator \u2014 they share a phone, address or device.<br>"
            "<b>How:</b> accounts are indexed in unordered_maps by phone / address / device; accounts sharing a value are connected, and a DFS finds each connected cluster.<br>"
            "<b>Cluster is risky if:</b> it has \u2265 3 accounts, OR shares a phone or device, OR any member already shows another signal. &nbsp;<b>Points:</b> +%1 per member").arg(c.pointsLinkedGroup));
        guideLbls_[5]->setText(QString("<b>Idea:</b> money arrives and is forwarded almost immediately, so the account is only a pipe.<br>"
            "<b>How:</b> when an account sends, the total it received in the window is summed from its incoming Deque.<br>"
            "<b>Trigger now:</b> received \u2265 %1 within %2 min AND the outgoing transfer is \u2265 %3% of that total. &nbsp;<b>Points:</b> +%4")
            .arg(moneyQ(c.rapidPassMinAmount)).arg(c.rapidPassWindowMinutes).arg(c.rapidPassRatioPct, 0, 'f', 0).arg(c.pointsRapidPass));
        guideScore_->setText(QString("Each rule adds its points once per account. Fan-Out and Fan-In share one bucket. Accounts that RECEIVE money from a Fan-Out, Structuring or Pass-Through transfer also get +%5 (Receiver). The total is capped at 100.<br>"
            "<b style='color:#EF4444'>HIGH</b> = score &gt; %1 &nbsp;&nbsp; <b style='color:#F59E0B'>MEDIUM</b> = %2 to %1 &nbsp;&nbsp; <b style='color:#10B981'>LOW</b> = below %2.<br>"
            "Every new pattern creates an alert in a FIFO queue; the investigator can Confirm (freezes the account), Escalate or Dismiss, and Undo the last action (Stack).")
            .arg(c.highRiskThreshold).arg(c.mediumRiskThreshold).arg(c.pointsReceiver));
    }
    void syncConfigUI() {
        const fs::FraudConfig& c = engine_.config();
        cfgLim_->setValue(c.reportingLimit); cfgStruct_->setValue(c.structuringMinCount); cfgFanOut_->setValue(c.fanOutThreshold); cfgFanIn_->setValue(c.fanInThreshold);
        cfgPtsCyc_->setValue(c.pointsCircular); cfgPtsFan_->setValue(c.pointsFan); cfgPtsStr_->setValue(c.pointsStructuring); cfgPtsLnk_->setValue(c.pointsLinkedGroup); cfgHigh_->setValue(c.highRiskThreshold);
    }
    void refreshInspector() {
        const fs::Account* a = selId_.empty() ? nullptr : engine_.findAccount(selId_);
        if (!a) { inspName_->setText("Select a node"); inspBadge_->setText("NONE"); inspBar_->setValue(0); inspFlags_->setText("-"); inspConn_->setText("-"); inspWin_->setText("Deques: -"); inspFrzBtn_->setEnabled(false); return; }
        inspName_->setText(qs(a->id + " — " + a->name)); inspBar_->setValue(a->riskScore);
        QString col = tierCol(a->riskLevel).name(), bg = a->riskLevel == "HIGH" ? "#450A0A" : (a->riskLevel == "MEDIUM" ? "#451A03" : "#064E3B");
        inspBar_->setStyleSheet(QString("QProgressBar::chunk{background:%1;border-radius:4px;}").arg(col));
        inspBadge_->setText(QString("%1 (%2/100)").arg(qs(a->riskLevel)).arg(a->riskScore));
        inspBadge_->setStyleSheet(QString("background:%1;color:%2;padding:4px 10px;border-radius:6px;font-weight:700;font-size:11px;").arg(bg, col));
        inspMeta_->setText(QString("Balance: %1 | %2\nPhone: %3 | Device: %4\nAddress: %5").arg(moneyQ(a->balance), a->isFrozen ? "FROZEN" : "Active", qs(a->phone), qs(a->deviceId), qs(a->address)));
        QStringList sl;
        if (a->hasCircular) sl << "• Circular Transfer"; if (a->hasFanOut) sl << "• Fan-Out Burst"; if (a->hasFanIn) sl << "• Fan-In Collection";
        if (a->hasStructuring) sl << "• Structuring"; if (a->hasLinkedGroup) sl << "• Linked Group"; if (a->hasRapidPassThrough) sl << "• Rapid Pass-Through"; if (a->hasSuspiciousReceipt) sl << "• Received from suspicious activity";
        inspFlags_->setText(sl.isEmpty() ? "Clean — no signals." : sl.join("\n"));
        {
            std::vector<fs::GraphEdge> es = engine_.graph().allEdges(); double oA = 0, iA = 0; std::unordered_map<std::string, bool> oT, iF;
            for (int i = 0; i < es.size(); ++i) { if (es[i].fromId == a->id) { oA += es[i].amount; oT.insert_or_assign(es[i].toId, true); } if (es[i].toId == a->id) { iA += es[i].amount; iF.insert_or_assign(es[i].fromId, true); } }
            inspConn_->setText(QString("Sent: %1 to %2 account(s)\nReceived: %3 from %4 account(s)").arg(moneyQ(oA)).arg(oT.size()).arg(moneyQ(iA)).arg(iF.size()));
        }
        inspWin_->setText(QString("Deques: %1 out(1h) | %2 in(1h) | %3 out(24h)").arg(a->outWindow1h.size()).arg(a->inWindow1h.size()).arg(a->structWindow24h.size()));
        inspFrzBtn_->setEnabled(true); inspFrzBtn_->setText(a->isFrozen ? "Unfreeze Account" : "Freeze Account");
    }
    void refreshAccounts() {
        QString q = accSearch_->text().trimmed().toLower(); int rf = accFilter_->currentIndex();
        const fs::Account* hit = q.isEmpty() ? nullptr : engine_.findAccount(accSearch_->text().trimmed().toStdString());
        accHint_->setText(hit ? QString("O(1) average unordered_map match: %1 (%2) — %3/100").arg(qs(hit->id), qs(hit->name)).arg(hit->riskScore) : "Accounts ranked by Risk Score via the custom MaxHeap.");
        std::vector<fs::Account> rk = engine_.getRankedAccounts(accSuspOnly_->isChecked()); accTbl_->setRowCount(0);
        for (int i = 0; i < rk.size(); ++i) {
            const fs::Account& a = rk[i];
            if ((rf == 1 && a.riskLevel != "HIGH") || (rf == 2 && a.riskLevel != "MEDIUM") || (rf == 3 && a.riskLevel != "LOW")) continue;
            if (!q.isEmpty() && !qs(a.id).toLower().contains(q) && !qs(a.name).toLower().contains(q)) continue;
            QStringList sigs; if (a.hasCircular) sigs << "Cycle"; if (a.hasFanOut) sigs << "FanOut"; if (a.hasFanIn) sigs << "FanIn"; if (a.hasStructuring) sigs << "Struct"; if (a.hasLinkedGroup) sigs << "Linked"; if (a.hasRapidPassThrough) sigs << "PassThru"; if (a.hasSuspiciousReceipt) sigs << "Receiver";
            setRow(accTbl_, {qs(a.id), qs(a.name), qs(a.phone), qs(a.address), qs(a.deviceId), moneyQ(a.balance), QString::number(a.riskScore), qs(a.riskLevel), a.isFrozen ? "FROZEN" : "Active", sigs.isEmpty() ? "Clean" : sigs.join(", ")}, 7, tierCol(a.riskLevel));
        }
    }
    void refreshTx() {
        QString q = txSearch_->text().trimmed().toLower(); bool flg = txFlagOnly_->isChecked();
        const auto& txs = engine_.getTransactions(); txTbl_->setRowCount(0);
        for (size_t i = txs.size(); i > 0; --i) {
            const fs::Transaction& t = txs[i - 1]; if (flg && !t.isCycleEdge && t.flagSummary.empty()) continue;
            if (!q.isEmpty() && !qs(t.txId).toLower().contains(q) && !qs(t.fromId).toLower().contains(q) && !qs(t.toId).toLower().contains(q)) continue;
            setRow(txTbl_, {qs(t.txId), qs(t.fromId), qs(t.toId), moneyQ(t.amount), qs(t.timestampStr), t.isCycleEdge ? "RED CYCLE" : "-", t.flagSummary.empty() ? "Normal" : qs(t.flagSummary)}, 5, t.isCycleEdge ? QColor("#EF4444") : QColor("#A8A2CF"), t.isCycleEdge);
        }
    }
    void refreshAnalysis() {
        const auto& ps = engine_.getPatterns(); patTbl_->setRowCount(0);
        for (int i = 0; i < ps.size(); ++i) setRow(patTbl_, {qs(ps[i].patternId), qs(ps[i].type), qs(ps[i].primaryAccountId), "+" + QString::number(ps[i].points), qs(ps[i].timestampStr), qs(ps[i].description)});
        patTbl_->resizeColumnsToContents();
        const auto& gs = engine_.getLinkedGroups(); lnkTbl_->setRowCount(0);
        for (int i = 0; i < gs.size(); ++i) {
            QStringList ac, at; for (int j = 0; j < gs[i].accountIds.size(); ++j) ac << qs(gs[i].accountIds[j]); for (int j = 0; j < gs[i].sharedAttributes.size(); ++j) at << qs(gs[i].sharedAttributes[j]);
            setRow(lnkTbl_, {"Group #" + QString::number(gs[i].groupId), gs[i].isRisky ? "RISKY (+15)" : "WATCH", ac.join(", "), at.join(" | ")}, 1, gs[i].isRisky ? QColor("#EF4444") : QColor("#F59E0B"));
        }
        std::vector<fs::Account> rk = engine_.getRankedAccounts(false); rnkTbl_->setRowCount(0); const fs::FraudConfig& c = engine_.config();
        for (int i = 0; i < rk.size(); ++i) {
            const fs::Account& a = rk[i];
            setRow(rnkTbl_, {"#" + QString::number(i + 1), qs(a.id), qs(a.name), QString::number(a.riskScore) + "/100", qs(a.riskLevel),
                             QString::number(a.hasCircular ? c.pointsCircular : 0), QString::number((a.hasFanOut || a.hasFanIn) ? c.pointsFan : 0),
                             QString::number(a.hasStructuring ? c.pointsStructuring : 0), QString::number(a.hasLinkedGroup ? c.pointsLinkedGroup : 0),
                             QString::number(a.hasRapidPassThrough ? c.pointsRapidPass : 0), QString::number(a.hasSuspiciousReceipt ? c.pointsReceiver : 0)}, 4, tierCol(a.riskLevel));
        }
    }
    void refreshAlerts() {
        qStats_->setText(QString("FIFO deque Pending: %1  |  Custom Stack Undo: %2").arg(engine_.pendingAlertCount()).arg(engine_.undoCount()));
        const fs::Alert* f = engine_.peekNextAlert(); bool has = (f != nullptr);
        btnConf_->setEnabled(has); btnEsc_->setEnabled(has); btnDism_->setEnabled(has); btnUndo_->setEnabled(engine_.undoCount() > 0);
        if (f) {
            const fs::Account* a = engine_.findAccount(f->accountId);
            actHdr_->setText(QString("%1 — %2").arg(qs(f->alertId), qs(f->patternType))); actSev_->setText(qs(f->severity));
            actSev_->setStyleSheet(QString("background:%1;color:%2;padding:5px;border-radius:6px;font-weight:700;").arg(f->severity == "HIGH" ? "#450A0A" : (f->severity == "MEDIUM" ? "#451A03" : "#064E3B"), tierCol(f->severity).name()));
            actMeta_->setText(QString("Account: %1 (%2) | Detected: %3").arg(qs(f->accountId), a ? qs(a->name) : "Unknown", qs(f->timestampStr)));
            actDet_->setText(qs(f->details));
        } else {
            actHdr_->setText("Queue Empty"); actSev_->setText("CLEAR"); actSev_->setStyleSheet("background:#064E3B;color:#34D399;padding:5px;border-radius:6px;font-weight:700;");
            actMeta_->setText("No pending alerts."); actDet_->setText("Use Undo to restore the last reviewed alert.");
        }
        const auto& pq = engine_.getPendingAlerts(); pqTbl_->setRowCount(0);
        for (int i = 0; i < pq.size(); ++i) setRow(pqTbl_, {qs(pq[i].alertId), qs(pq[i].accountId), qs(pq[i].patternType), qs(pq[i].severity), qs(pq[i].timestampStr)}, 3, tierCol(pq[i].severity));
        const auto& rv = engine_.getReviewedAlerts(); revTbl_->setRowCount(0);
        for (size_t i = rv.size(); i > 0; --i) setRow(revTbl_, {qs(rv[i - 1].alertId), qs(rv[i - 1].accountId), qs(rv[i - 1].patternType), qs(rv[i - 1].status), qs(rv[i - 1].investigatorNote)});
    }
    void refreshSummary() {
        kpiAcc_->setText(QString::number(engine_.accountCount())); kpiSusp_->setText(QString::number(engine_.suspiciousAccountCount()));
        kpiHigh_->setText(QString::number(engine_.highRiskCount())); kpiAlert_->setText(QString::number(engine_.pendingAlertCount()));
        {
            const auto& all = engine_.getAccounts(); int hi = 0, me = 0, lo = 0, fr = 0;
            for (const auto& entry : all) { const fs::Account& account = entry.second; if (account.riskLevel == "HIGH") ++hi; else if (account.riskLevel == "MEDIUM") ++me; else ++lo; if (account.isFrozen) ++fr; }
            kpiFrozen_->setText(QString::number(fr));
            distLbl_->setText(QString("<span style='color:#A8A2CF'>Risk distribution &nbsp;</span> <b style='color:#EF4444'>● HIGH %1</b> &nbsp;&nbsp; <b style='color:#F59E0B'>● MEDIUM %2</b> &nbsp;&nbsp; <b style='color:#10B981'>● LOW %3</b>").arg(hi).arg(me).arg(lo));
            updateGuide();
        }
        topPill_->setText(QString("%1 Accounts | %2 Tx | %3 Pending").arg(engine_.accountCount()).arg(engine_.transactionCount()).arg(engine_.pendingAlertCount()));
    }
    void refreshTransactionInputs() {
        QString pf = txFromIn_->currentText(), pt = txToIn_->currentText(); txFromIn_->clear(); txToIn_->clear();
        const auto accounts = engine_.getRankedAccounts(false);
        for (const auto& account : accounts) { txFromIn_->addItem(qs(account.id)); txToIn_->addItem(qs(account.id)); }
        if (!pf.isEmpty()) txFromIn_->setEditText(pf); if (!pt.isEmpty()) txToIn_->setEditText(pt); else if (accounts.size() >= 2) txToIn_->setCurrentIndex(1);
    }
    void refreshAccountViews(bool freshGraph = false) {
        refreshSummary();
        graph_->rebuildFromEngine(freshGraph); refreshInspector(); refreshAccounts(); refreshAnalysis(); refreshAlerts();
        refreshTransactionInputs();
    }
    void refreshAll(bool freshGraph = false) {
        refreshAccountViews(freshGraph);
        refreshTx();
    }
    void refreshReviewViews() {
        refreshSummary();
        graph_->rebuildFromEngine(false);
        refreshInspector(); refreshAccounts(); refreshAlerts();
    }
    // Keep account selection, graph binding, and all visible data in sync after
    // replacing the workspace from disk, demo data, or the remote database.
    void finishWorkspaceLoad(bool bindGraph = false) {
        const auto ranked = engine_.getRankedAccounts(false);
        selId_ = ranked.empty() ? std::string() : ranked.front().id;
        if (bindGraph) graph_->setEngine(&engine_);
        else graph_->setSelectedAccount(selId_);
        refreshAll(true);
    }
private slots:
    void onLoadDemo() {
        engine_.clearAllData(); int al = 0, as = 0, tl = 0, ts = 0; std::string e, f; std::vector<std::string> te; bool fromFiles = false;
        if (engine_.loadAccountsFromFile(dataDir_ + "/accounts.txt", al, as, e) && al > 0) { engine_.loadTransactionsFromFile(dataDir_ + "/transactions.txt", tl, ts, te, f); fromFiles = true; }
        else engine_.generateRealisticDemoDataset();
        finishWorkspaceLoad(); statusBar()->showMessage(fromFiles ? "Loaded data/accounts.txt and data/transactions.txt." : "Loaded built-in demo dataset.");
    }
    void onToggleFreeze() { const fs::Account* cur = engine_.findAccount(selId_); if (!cur) return; fs::Account u = *cur; u.isFrozen = !cur->isFrozen; std::string e; if (engine_.updateAccount(u, e)) refreshReviewViews(); }
    void onAddAcc() { AccountDialog d(nullptr, this); if (d.exec() == QDialog::Accepted) { std::string e; fs::Account a = d.result(); if (!engine_.addAccount(a, e)) QMessageBox::warning(this, "Error", qs(e)); else { selId_ = a.id; refreshAccountViews(); } } }
    void onEditAcc() { int r = accTbl_->currentRow(); if (r < 0) return; const fs::Account* ex = engine_.findAccount(accTbl_->item(r, 0)->text().toStdString()); if (!ex) return; AccountDialog d(ex, this); if (d.exec() == QDialog::Accepted) { std::string e; if (!engine_.updateAccount(d.result(), e)) QMessageBox::warning(this, "Error", qs(e)); else refreshAll(false); } }
    void onDelAcc() { int r = accTbl_->currentRow(); if (r < 0) return; std::string id = accTbl_->item(r, 0)->text().toStdString(); if (QMessageBox::question(this, "Delete", "Delete " + qs(id) + "?") == QMessageBox::Yes) { std::string e; if (engine_.deleteAccount(id, e)) { if (selId_ == id) selId_.clear(); refreshAll(false); } } }
    void onSubmitTx() {
        std::string id = txIdIn_->text().trimmed().toStdString(); if (id.empty()) { id = "TX-" + std::to_string(7001 + engine_.transactionCount()); txIdIn_->setText(qs(id)); }
        std::string err;
        if (!engine_.addTransaction(id, txFromIn_->currentText().trimmed().toStdString(), txToIn_->currentText().trimmed().toStdString(), txAmtIn_->value(), txTimeIn_->text().trimmed().toStdString(), err)) { txFb_->setStyleSheet("color:#F87171;font-weight:600;"); txFb_->setText("Rejected: " + qs(err)); return; }
        txFb_->setStyleSheet("color:#34D399;font-weight:600;"); txFb_->setText("Accepted " + qs(id)); txIdIn_->setText(QString("TX-%1").arg(static_cast<qulonglong>(7001ULL + static_cast<qulonglong>(engine_.transactionCount())))); refreshAll(false);
    }
    void handleReview(const std::string& dec) { std::string e; if (engine_.reviewNextAlert(dec, alertNote_->text().trimmed().toStdString(), e)) { alertNote_->clear(); refreshReviewViews(); } }
    void onUndoReview() { std::string rid, e; if (!engine_.undoLastReview(rid, e)) QMessageBox::information(this, "Undo", qs(e)); else { refreshReviewViews(); statusBar()->showMessage("Restored " + qs(rid)); } }
    void onLoadAccFile() { QString p = QFileDialog::getOpenFileName(this, "Open accounts.txt", qs(dataDir_), "Text (*.txt *.csv)"); if (p.isEmpty()) return; int l, s; std::string e; if (engine_.loadAccountsFromFile(p.toStdString(), l, s, e)) refreshAll(true); else QMessageBox::warning(this, "Error", qs(e)); }
    void onLoadTxFile() { QString p = QFileDialog::getOpenFileName(this, "Open transactions.txt", qs(dataDir_), "Text (*.txt *.csv)"); if (p.isEmpty()) return; int l, s; std::vector<std::string> es; std::string f; if (engine_.loadTransactionsFromFile(p.toStdString(), l, s, es, f)) { refreshAll(false); statusBar()->showMessage(QString("Loaded %1 tx (%2 skipped)").arg(l).arg(s)); } else QMessageBox::warning(this, "Error", qs(f)); }
    void onSaveAll() { QDir().mkpath(qs(dataDir_)); if (engine_.saveAccountsToFile(dataDir_ + "/accounts.txt") && engine_.saveTransactionsToFile(dataDir_ + "/transactions.txt") && engine_.saveAlertsToFile(dataDir_ + "/alerts.txt") && engine_.saveConfig("fraudshield_config.txt")) QMessageBox::information(this, "Saved", "Saved accounts, transactions, alerts & config."); }
    void onDbLoad() {
        fsdb::DbConfig cfg = fsdb::loadDbConfig();
        if (!cfg.valid()) { QMessageBox::warning(this, "Database", "fraudshield_db.txt not found.\nCreate it with:\nhost=<tailscale-ip>\nport=8765\ntoken=<secret>"); return; }
        QString dir = QDir::tempPath(), err, fa = dir + "/fs_db_acc.txt", ft = dir + "/fs_db_tx.txt", fl = dir + "/fs_db_alt.txt";
        if (!fsdb::pullToFile(cfg, "accounts", fa, err) || !fsdb::pullToFile(cfg, "transactions", ft, err) || !fsdb::pullToFile(cfg, "alerts", fl, err)) { QMessageBox::warning(this, "Database error", err); return; }
        QFile probe(fa); bool hasRows = false;
        if (probe.open(QIODevice::ReadOnly | QIODevice::Text)) { while (!probe.atEnd()) { QByteArray ln = probe.readLine().trimmed(); if (!ln.isEmpty() && ln[0] != '#') { hasRows = true; break; } } }
        if (!hasRows) { statusBar()->showMessage("Database is empty - use Save to DB first."); return; }
        engine_.clearAllData(); int al = 0, as = 0, tl = 0, ts = 0, ar = 0; std::string e, f; std::vector<std::string> te;
        engine_.loadAccountsFromFile(fa.toStdString(), al, as, e); engine_.loadTransactionsFromFile(ft.toStdString(), tl, ts, te, f); engine_.loadAlertsFromFile(fl.toStdString(), ar);
        finishWorkspaceLoad(); statusBar()->showMessage(QString("Loaded from DB: %1 accounts, %2 transactions, %3 alerts").arg(al).arg(tl).arg(ar));
    }
    void onDbSave() {
        fsdb::DbConfig cfg = fsdb::loadDbConfig();
        if (!cfg.valid()) { QMessageBox::warning(this, "Database", "fraudshield_db.txt not found.\nCreate it with:\nhost=<tailscale-ip>\nport=8765\ntoken=<secret>"); return; }
        if (engine_.accountCount() == 0 && QMessageBox::question(this, "Database", "Workspace is empty. This will ERASE the data on the server. Continue?") != QMessageBox::Yes) return;
        QString dir = QDir::tempPath(), err, fa = dir + "/fs_db_acc.txt", ft = dir + "/fs_db_tx.txt", fl = dir + "/fs_db_alt.txt";
        if (!engine_.saveAccountsToFile(fa.toStdString()) || !engine_.saveTransactionsToFile(ft.toStdString()) || !engine_.saveAlertsToFile(fl.toStdString())) { QMessageBox::warning(this, "Database", "Could not write temp files."); return; }
        if (!fsdb::pushFromFile(cfg, "accounts", fa, err) || !fsdb::pushFromFile(cfg, "transactions", ft, err) || !fsdb::pushFromFile(cfg, "alerts", fl, err)) { QMessageBox::warning(this, "Database error", err); return; }
        statusBar()->showMessage("Saved to database.");
    }
    void onExportReport() { QString p = QFileDialog::getSaveFileName(this, "Export Report", "FraudShield_Report.txt", "Text (*.txt)"); if (!p.isEmpty() && engine_.exportTextReport(p.toStdString())) statusBar()->showMessage("Report saved to " + p); }
    void onApplyConfig() {
        fs::FraudConfig c = engine_.config(); c.reportingLimit = cfgLim_->value(); c.structuringMinCount = cfgStruct_->value(); c.fanOutThreshold = cfgFanOut_->value(); c.fanInThreshold = cfgFanIn_->value();
        c.pointsCircular = cfgPtsCyc_->value(); c.pointsFan = cfgPtsFan_->value(); c.pointsStructuring = cfgPtsStr_->value(); c.pointsLinkedGroup = cfgPtsLnk_->value(); c.highRiskThreshold = cfgHigh_->value();
        engine_.setConfig(c); engine_.saveConfig("fraudshield_config.txt"); refreshAll(false); statusBar()->showMessage("Config applied & saved.");
    }
public:
    explicit FraudShieldWindow(QWidget* p = nullptr) : QMainWindow(p) {
        setWindowTitle("FraudShield — Smart Banking Fraud Detection & Risk Alert System"); resize(1360, 820); setMinimumSize(1080, 680);
        buildUI(); engine_.loadConfig("fraudshield_config.txt"); syncConfigUI();
        int al = 0, as = 0, tl = 0, ts = 0, ar = 0; std::string e, f; std::vector<std::string> te;
        if (engine_.loadAccountsFromFile(dataDir_ + "/accounts.txt", al, as, e) && al > 0) { engine_.loadTransactionsFromFile(dataDir_ + "/transactions.txt", tl, ts, te, f); engine_.loadAlertsFromFile(dataDir_ + "/alerts.txt", ar); }
        else { engine_.generateRealisticDemoDataset(); selId_ = "ACC-1001"; }
        finishWorkspaceLoad(true);
    }
};
} // namespace fsgui
