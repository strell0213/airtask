#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QFile>
#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QTimeEdit>
#include <QCalendarWidget>
#include <QButtonGroup>
#include <QFileDialog>
#include <QMessageBox>
#include <QResizeEvent>
#include <algorithm>

#if defined(Q_OS_WIN)
#include <windows.h>
#include <windowsx.h>
#endif

static bool taskItemYLessThan(taskItem* a, taskItem* b)
{
    if (!a || !b) return a != nullptr;
    return a->mapToParent(QPoint(0, 0)).y() < b->mapToParent(QPoint(0, 0)).y();
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowIcon(QIcon(":/icon.ico"));

    m_settingManager = new settingsmanager();

    QString dbDir = m_settingManager->GetDatabaseDir();
    QString dbPath = QDir(dbDir).filePath("airtask.db");
    m_dbmanager = new dbmanager(dbPath);

    initMainWindow();
    initAddLayout();

    loadStyle();

    UpdateAllList();

    m_traymanager = new traymanager();
    m_traymanager->createTrayIcon(this);

    // Пример полиморфизма: регистрируем разные уведомители в общий список базового типа INotifier*
    m_notifiers.append(m_traymanager);
    m_notifiers.append(new ConsoleNotifier());

    m_telegramBot = new TelegramBot(m_dbmanager, m_settingManager, this);
    m_notifiers.append(m_telegramBot);
    connect(m_telegramBot, &TelegramBot::taskAdded, this, &MainWindow::UpdateAllList);

    // Автозапуск бота, если включена соответствующая настройка
    if (m_settingManager->GetTelegramAutoStart() && !m_settingManager->GetTelegramToken().isEmpty()) {
        m_telegramBot->StartBot();
    }

    settingsScreen = new QWidget();
    settingsScreen->setObjectName("settingsScreen");
    QVBoxLayout *screenLayout = new QVBoxLayout(settingsScreen);
    screenLayout->setContentsMargins(0, 0, 0, 0);

    settingsScrollArea = new QScrollArea(settingsScreen);
    settingsScrollArea->setWidgetResizable(true);
    settingsScrollArea->setFrameShape(QFrame::NoFrame);
    settingsScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    settingsScrollArea->setObjectName("settingsScrollArea");

    settingsContent = new QWidget();
    settingsContent->setObjectName("settingsContent");
    settingsScrollArea->setWidget(settingsContent);

    screenLayout->addWidget(settingsScrollArea);

    initSettings();
    UpdateSettings();
    stackedWidget->addWidget(settingsScreen);

    m_notifyTimer = new QTimer(this);
    connect(m_notifyTimer, &QTimer::timeout, this, &MainWindow::CheckDeadlines);
    m_notifyTimer->start(10000); // каждые 10 секунд


    m_updateTimer = new QTimer(this);
    connect(m_updateTimer, &QTimer::timeout, this, &MainWindow::UpdateAllTimer);
    m_updateTimer->start(10000);
}

MainWindow::~MainWindow()
{
    if (m_settingManager) {
        m_settingManager->SetWindowMinimized(!isVisible() || isMinimized());
    }
    qDeleteAll(m_notifiers);
    m_notifiers.clear();
    delete m_settingManager;
    delete m_dbmanager;
    delete ui;
}

bool MainWindow::isSavedMinimized() const
{
    if (m_settingManager) {
        return m_settingManager->GetWindowMinimized();
    }
    return false;
}

void MainWindow::showWindow()
{
    saveWindowState(false);
    show();
    raise();
    activateWindow();
}

void MainWindow::hideWindow()
{
    saveWindowState(true);
    hide();
}

void MainWindow::saveWindowState(bool minimized)
{
    if (m_settingManager) {
        m_settingManager->SetWindowMinimized(minimized);
    }
}

void MainWindow::closeEvent(QCloseEvent *event) {
    // Проверяем, активна ли иконка в трее
    if (m_traymanager->checkIcon()) {
        hideWindow();
        event->ignore();
    } else {
        saveWindowState(!isVisible() || isMinimized());
        event->accept();
    }
}

void MainWindow::initMainWindow()
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground); // Прозрачный фон для закругленных углов
    setMinimumSize(300, 300);
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    int savedW = m_settingManager->GetWindowWidth();
    int savedH = m_settingManager->GetWindowHeight();
    resize(savedW, savedH);

    QWidget *centralWidget = new QWidget(this);
    centralWidget->setObjectName("centralWidget"); // Для QSS
    setCentralWidget(centralWidget);

    mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(15, 15, 15, 15); // Отступы от края окна
    mainLayout->setSpacing(0);

    QWidget *headerWidget = new QWidget(this);
    QHBoxLayout *headerLayout = new QHBoxLayout(headerWidget);
    headerLayout->setContentsMargins(5, 0, 0, 15); // Отступ снизу до списка

    QLabel *titleLabel = new QLabel("AirTask", this);
    titleLabel->setObjectName("appTitle");
    titleLabel->installEventFilter(this);
    titleLabel->setCursor(Qt::OpenHandCursor);

    QPushButton *addButton = new QPushButton("+", this);
    addButton->setObjectName("addButton");
    addButton->setFixedSize(30, 30); // Квадратная кнопка

    QPushButton *settingsButton = new QPushButton(this);
    settingsButton->setObjectName("settingsButton");
    settingsButton->setIcon(QIcon(":/settigns.svg"));
    settingsButton->setFixedSize(30, 30); // Квадратная кнопка

    QPushButton *telegramButton = new QPushButton(this);
    telegramButton->setObjectName("telegramButton");
    telegramButton->setIcon(QIcon(":/telegram.svg"));
    telegramButton->setFixedSize(30, 30); // Квадратная кнопка

    connect(addButton, &QPushButton::clicked, this, &MainWindow::onAddTaskButtonOnClick);
    connect(telegramButton, &QPushButton::clicked, this, &MainWindow::onTelegramButtonOnClick);
    connect(settingsButton, &QPushButton::clicked, this, [this](){
        if(stackedWidget->currentIndex() == 0) {
            stackedWidget->setCurrentIndex(1); // Показать настройки
        } else {
            stackedWidget->setCurrentIndex(0); // Вернуться к задачам
        }
    });

    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch(); // Сдвигает кнопку вправо
    headerLayout->addWidget(telegramButton);
    headerLayout->addWidget(settingsButton);
    headerLayout->addWidget(addButton);

    mainLayout->addWidget(headerWidget);

    QWidget *tabsWidget = new QWidget(this);
    tabsWidget->setMinimumWidth(0);
    tabsLayout = new QHBoxLayout(tabsWidget);
    tabsLayout->setContentsMargins(5, 0, 5, 8);
    tabsLayout->setSpacing(6);
    tabsLayout->addStretch();                        // кнопки прижаты влево, stretch справа
    mainLayout->addWidget(tabsWidget);

    m_filterGroup = new QButtonGroup(this);
    m_filterGroup->setExclusive(true);

    connect(m_filterGroup, &QButtonGroup::idClicked, this, [this](int btnIndex){
        if (btnIndex == 0) {
            m_currentProjectId = -1;  // показать все
        } else {
            m_currentProjectId = m_projects[btnIndex - 1].id; // индекс проекта в БД
        }
        UpdateListTask();
    });

    stackedWidget = new QStackedWidget(this);
    mainLayout->addWidget(stackedWidget);

    taskListScreen = new QScrollArea(this);
    taskListScreen->setWidgetResizable(true);
    taskListScreen->setFrameShape(QFrame::NoFrame); // Убираем рамку скролла
    taskListScreen->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // Убираем горизонтальный скролл
    taskListScreen->setObjectName("taskScrollArea");
    taskListScreen->setMinimumSize(0, 0);

    m_scrollContent = new QWidget();
    m_scrollContent->setMinimumWidth(0);
    scrollLayout = new QVBoxLayout(m_scrollContent); // Сохраняем лейаут, чтобы добавлять задачи
    scrollLayout->setSpacing(10);
    scrollLayout->setContentsMargins(10, 10, 10, 10);
    scrollLayout->addStretch(); // Чтобы элементы прижимались к верху

    taskListScreen->setWidget(m_scrollContent);
    stackedWidget->addWidget(taskListScreen);
}

void MainWindow::initAddLayout()
{
    // Контейнер для формы ввода в виде карточки
    inputContainer = new QWidget(this);
    inputContainer->setObjectName("inputContainer");
    inputContainer->setVisible(false); // Скрыт при запуске

    QVBoxLayout *inputLayout = new QVBoxLayout(inputContainer);
    inputLayout->setContentsMargins(12, 12, 12, 12);
    inputLayout->setSpacing(8);

    // Заголовок карточки
    QLabel *headerLabel = new QLabel("Новая задача", inputContainer);
    headerLabel->setObjectName("inputHeaderLabel");
    headerLabel->setStyleSheet("color: #a0a6b2; font-size: 13px; font-weight: bold; margin-bottom: 2px;");
    inputLayout->addWidget(headerLabel);

    // 1. Поле ввода текста задачи
    taskInput = new QLineEdit(inputContainer);
    taskInput->setPlaceholderText("Что нужно сделать?..");
    taskInput->setToolTip("Название задачи");
    taskInput->setObjectName("taskInput");
    taskInput->setClearButtonEnabled(true);
    connect(taskInput, &QLineEdit::returnPressed, this, &MainWindow::onAddTaskButtonToDBOnClick);
    inputLayout->addWidget(taskInput);

    // 2. Строка Категория + Метка (тег)
    QHBoxLayout *catTagLayout = new QHBoxLayout();
    catTagLayout->setSpacing(8);

    categoryCombo = new QComboBox(inputContainer);
    categoryCombo->setObjectName("categoryCombo");
    categoryCombo->setEditable(true);
    if (categoryCombo->lineEdit()) {
        categoryCombo->lineEdit()->setPlaceholderText("Категория...");
    }
    categoryCombo->setToolTip("Выберите категорию из списка или введите новую");
    categoryCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    loadProjectsAddComboBox();

    labelInput = new QLineEdit(inputContainer);
    labelInput->setObjectName("labelInput");
    labelInput->setPlaceholderText("Метка (тег)...");
    labelInput->setToolTip("Метка задачи для быстрой фильтрации (например: Важно, Дом, Покупки)");
    labelInput->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    catTagLayout->addWidget(categoryCombo, 1);
    catTagLayout->addWidget(labelInput, 1);
    inputLayout->addLayout(catTagLayout);

    // 3. Строка Дедлайна
    QHBoxLayout *deadlineLayout = new QHBoxLayout();
    deadlineLayout->setSpacing(6);

    QLabel *dlLabel = new QLabel("⏰ Дедлайн:", inputContainer);
    dlLabel->setStyleSheet("color: #8c93a0; font-size: 12px; font-weight: 500;");

    deadlineInput = new QDateTimeEdit(inputContainer);
    deadlineInput->setObjectName("deadlineInput");
    deadlineInput->setReadOnly(true);
    deadlineInput->setButtonSymbols(QAbstractSpinBox::NoButtons);
    deadlineInput->setDisplayFormat("dd.MM.yyyy HH:mm");
    deadlineInput->setDateTime(QDateTime::currentDateTime().addDays(1));
    deadlineInput->setToolTip("Срок выполнения задачи");
    deadlineInput->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    btnCalendar = new QPushButton("📅", inputContainer);
    btnCalendar->setObjectName("btnCalendar");
    btnCalendar->setFixedSize(32, 32);
    btnCalendar->setToolTip("Выбрать дату и время в календаре");
    btnCalendar->setCursor(Qt::PointingHandCursor);
    connect(btnCalendar, &QPushButton::clicked, this, &MainWindow::ShowDatePickerPopup);

    deadlineLayout->addWidget(dlLabel);
    deadlineLayout->addWidget(deadlineInput, 1);
    deadlineLayout->addWidget(btnCalendar);
    inputLayout->addLayout(deadlineLayout);

    // 4. Строка повторения уведомления
    QHBoxLayout *repeatLayout = new QHBoxLayout();
    repeatLayout->setSpacing(6);

    QLabel *repLabel = new QLabel("🔔 Повтор:", inputContainer);
    repLabel->setStyleSheet("color: #8c93a0; font-size: 12px; font-weight: 500;");

    repeatCombo = new QComboBox(inputContainer);
    repeatCombo->setObjectName("repeatCombo");
    repeatCombo->setToolTip("Частота повторения уведомления для задачи");
    repeatCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    repeatCombo->addItem("По стандарту");             // 0
    repeatCombo->addItem("Каждые 10 минут");          // 1
    repeatCombo->addItem("Каждые 30 минут");          // 2
    repeatCombo->addItem("Каждый час");               // 3
    repeatCombo->addItem("Каждые 3 часа");            // 4
    repeatCombo->addItem("Каждый день");              // 5
    repeatCombo->addItem("Каждую неделю");            // 6
    repeatCombo->addItem("Каждый месяц");             // 7

    repeatModeCombo = new QComboBox(inputContainer);
    repeatModeCombo->setObjectName("repeatModeCombo");
    repeatModeCombo->setToolTip("Когда отправлять повторные уведомления относительно дедлайна");
    repeatModeCombo->addItem("До дедлайна", static_cast<int>(TaskRepeatMode::BeforeDeadline));
    repeatModeCombo->addItem("После дедлайна", static_cast<int>(TaskRepeatMode::AfterDeadline));
    repeatModeCombo->addItem("До и после дедлайна", static_cast<int>(TaskRepeatMode::BeforeAndAfter));
    repeatModeCombo->setCurrentIndex(1);
    repeatModeCombo->setVisible(false);

    repeatLayout->addWidget(repLabel);
    repeatLayout->addWidget(repeatCombo, 1);
    repeatLayout->addWidget(repeatModeCombo, 1);
    inputLayout->addLayout(repeatLayout);

    // 4b. Дополнительные параметры повтора (время, день недели, число месяца)
    repeatDetailsWidget = new QWidget(inputContainer);
    repeatDetailsWidget->setObjectName("repeatDetailsWidget");
    repeatDetailsWidget->setVisible(false);

    QHBoxLayout *repeatDetailsLayout = new QHBoxLayout(repeatDetailsWidget);
    repeatDetailsLayout->setContentsMargins(0, 0, 0, 0);
    repeatDetailsLayout->setSpacing(6);

    repeatDetailsLabel = new QLabel("Время:", repeatDetailsWidget);
    repeatDetailsLabel->setStyleSheet("color: #8c93a0; font-size: 12px;");

    repeatDayOfWeekCombo = new QComboBox(repeatDetailsWidget);
    repeatDayOfWeekCombo->setObjectName("repeatDayOfWeekCombo");
    repeatDayOfWeekCombo->setToolTip("День недели для еженедельного уведомления");
    repeatDayOfWeekCombo->addItem("Понедельник", 1);
    repeatDayOfWeekCombo->addItem("Вторник", 2);
    repeatDayOfWeekCombo->addItem("Среда", 3);
    repeatDayOfWeekCombo->addItem("Четверг", 4);
    repeatDayOfWeekCombo->addItem("Пятница", 5);
    repeatDayOfWeekCombo->addItem("Суббота", 6);
    repeatDayOfWeekCombo->addItem("Воскресенье", 7);

    repeatDayOfMonthSpin = new QSpinBox(repeatDetailsWidget);
    repeatDayOfMonthSpin->setObjectName("repeatDayOfMonthSpin");
    repeatDayOfMonthSpin->setToolTip("Число месяца для ежемесячного уведомления");
    repeatDayOfMonthSpin->setRange(1, 31);
    repeatDayOfMonthSpin->setValue(QDate::currentDate().day());
    repeatDayOfMonthSpin->setSuffix("-е число");

    repeatTimeEdit = new QTimeEdit(repeatDetailsWidget);
    repeatTimeEdit->setObjectName("repeatTimeEdit");
    repeatTimeEdit->setDisplayFormat("HH:mm");
    repeatTimeEdit->setTime(QTime::currentTime());
    repeatTimeEdit->setToolTip("Время срабатывания уведомления");

    repeatDetailsLayout->addWidget(repeatDetailsLabel);
    repeatDetailsLayout->addWidget(repeatDayOfWeekCombo);
    repeatDetailsLayout->addWidget(repeatDayOfMonthSpin);
    repeatDetailsLayout->addWidget(repeatTimeEdit, 1);

    inputLayout->addWidget(repeatDetailsWidget);

    connect(repeatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (repeatModeCombo) repeatModeCombo->setVisible(idx != 0);
        if (idx == 5) { // Каждый день
            repeatDetailsWidget->setVisible(true);
            repeatDetailsLabel->setText("Время:");
            repeatDayOfWeekCombo->setVisible(false);
            repeatDayOfMonthSpin->setVisible(false);
            repeatTimeEdit->setVisible(true);
        } else if (idx == 6) { // Каждую неделю
            repeatDetailsWidget->setVisible(true);
            repeatDetailsLabel->setText("День и время:");
            repeatDayOfWeekCombo->setVisible(true);
            repeatDayOfMonthSpin->setVisible(false);
            repeatTimeEdit->setVisible(true);
        } else if (idx == 7) { // Каждый месяц
            repeatDetailsWidget->setVisible(true);
            repeatDetailsLabel->setText("Число и время:");
            repeatDayOfWeekCombo->setVisible(false);
            repeatDayOfMonthSpin->setVisible(true);
            repeatTimeEdit->setVisible(true);
        } else {
            repeatDetailsWidget->setVisible(false);
        }
    });

    // 5. Кнопки Добавить и Отмена
    QHBoxLayout *buttonsLayout = new QHBoxLayout();
    buttonsLayout->setSpacing(8);

    QPushButton *cancelButton = new QPushButton("Отмена", inputContainer);
    cancelButton->setObjectName("PBCancelAddTask");
    cancelButton->setCursor(Qt::PointingHandCursor);
    cancelButton->setToolTip("Закрыть форму добавления (Esc)");
    connect(cancelButton, &QPushButton::clicked, this, [this]() {
        inputContainer->setVisible(false);
    });

    QPushButton *addbutton = new QPushButton("➕ Добавить задачу", inputContainer);
    addbutton->setObjectName("PBAddTaskToDB");
    addbutton->setCursor(Qt::PointingHandCursor);
    addbutton->setToolTip("Добавить задачу в список (Enter)");
    connect(addbutton, &QPushButton::clicked, this, &MainWindow::onAddTaskButtonToDBOnClick);

    buttonsLayout->addStretch();
    buttonsLayout->addWidget(cancelButton);
    buttonsLayout->addWidget(addbutton);
    inputLayout->addLayout(buttonsLayout);

    // Добавляем форму в основной лайаут (между заголовком и списком)
    mainLayout->insertWidget(1, inputContainer);
}

void MainWindow::initSettings()
{
    QVBoxLayout *layout = new QVBoxLayout(settingsContent);
    layout->setContentsMargins(10, 10, 10, 30);
    layout->setSpacing(12);

    QLabel *label = new QLabel("Настройки программы", settingsContent);
    label->setStyleSheet("color: white; font-size: 18px; font-weight: bold;");

    // 1. База данных
    QWidget *dbWidget = new QWidget(settingsContent);
    QVBoxLayout *dbLayout = new QVBoxLayout(dbWidget);
    dbLayout->setContentsMargins(0, 5, 0, 5);

    QLabel *dbLabel = new QLabel("Путь к базе данных", dbWidget);
    dbLabel->setStyleSheet("color: white; font-size: 14px; font-weight: 500;");

    QHBoxLayout *dbPathLayout = new QHBoxLayout();
    dbPathLayout->setSpacing(6);

    QLineEdit *dbPathEdit = new QLineEdit(dbWidget);
    dbPathEdit->setObjectName("dbPathEdit");
    dbPathEdit->setReadOnly(true);
    dbPathEdit->setText(m_settingManager->GetDatabaseDir());
    dbPathEdit->setToolTip(m_settingManager->GetDatabaseDir());

    QPushButton *btnSelectDbDir = new QPushButton("Обзор...", dbWidget);
    btnSelectDbDir->setObjectName("btnSelectDbDir");
    btnSelectDbDir->setCursor(Qt::PointingHandCursor);

    connect(btnSelectDbDir, &QPushButton::clicked, this, [this, dbPathEdit]() {
        QString currentDir = m_settingManager->GetDatabaseDir();
        QString selectedDir = QFileDialog::getExistingDirectory(
            this,
            "Выберите папку для базы данных",
            currentDir,
            QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

        if (!selectedDir.isEmpty()) {
            selectedDir = QDir::toNativeSeparators(selectedDir);
            QString currentNormalized = QDir::toNativeSeparators(currentDir);
            if (QString::compare(selectedDir, currentNormalized, Qt::CaseInsensitive) != 0) {
                if (m_dbmanager->ChangeDatabasePath(selectedDir)) {
                    m_settingManager->SetDatabaseDir(selectedDir);
                    dbPathEdit->setText(selectedDir);
                    dbPathEdit->setToolTip(selectedDir);

                    UpdateAllList();
                    UpdateProjectTabs();
                    loadProjectsAddComboBox();
                    UpdateSettings();
                } else {
                    QMessageBox::warning(this, "Ошибка", "Не удалось переместить базу данных в выбранную папку.");
                }
            }
        }
    });

    dbPathLayout->addWidget(dbPathEdit);
    dbPathLayout->addWidget(btnSelectDbDir);
    dbLayout->addWidget(dbLabel);
    dbLayout->addLayout(dbPathLayout);

    // 2. Прозрачность и автозапуск
    int currentOpacity = m_settingManager->GetOpacityApp();
    bool currentStartUp = m_settingManager->GetStartUp();

    QWidget *opacityWidget = new QWidget(settingsContent);
    QVBoxLayout *opacityLayout = new QVBoxLayout(opacityWidget);
    opacityLayout->setContentsMargins(0, 5, 0, 5);

    QLabel *opacityLabel = new QLabel("Прозрачность", opacityWidget);
    opacityLabel->setStyleSheet("color: white; font-size: 14px; font-weight: 500;");

    QSlider *slider = new QSlider(Qt::Horizontal, opacityWidget);
    slider->setMinimum(20);
    slider->setMaximum(100);
    slider->setValue(currentOpacity);
    setWindowOpacity(currentOpacity / 100.0);

    connect(slider, &QSlider::valueChanged, this, [this](int value){
        setWindowOpacity(value / 100.0);
    });

    connect(slider, &QSlider::sliderReleased, this, [this, slider](){
        setWindowOpacity(slider->value() / 100.0);
        m_settingManager->SetOpacityApp(slider->value());
    });

    QCheckBox *startUpCheck = new QCheckBox(opacityWidget);
    startUpCheck->setText("Запускать программу при запуске системы");
    startUpCheck->setChecked(currentStartUp);
    connect(startUpCheck, &QCheckBox::toggled, this, [this](bool value){
        m_settingManager->SetStartUp(value);
    });

    opacityLayout->addWidget(opacityLabel);
    opacityLayout->addWidget(slider);
    opacityLayout->addWidget(startUpCheck);

    // 3. Уведомления
    bool currentNotify = m_settingManager->GetNotify();
    QWidget *notifyWidget = new QWidget(settingsContent);
    QVBoxLayout *notifyLayout = new QVBoxLayout(notifyWidget);
    notifyLayout->setContentsMargins(0, 0, 0, 5);

    QLabel *notifyLabel = new QLabel("Уведомления", notifyWidget);
    notifyLabel->setStyleSheet("color: white; font-size: 14px; font-weight: 500;");

    QCheckBox *notifyCheck = new QCheckBox(notifyWidget);
    notifyCheck->setText("Показывать уведомления по дедлайнам");
    notifyCheck->setChecked(currentNotify);
    connect(notifyCheck, &QCheckBox::toggled, this, [this](bool value){
        m_settingManager->SetNotify(value);
        m_notify = value;
    });

    QHBoxLayout *notifyGraceLayout = new QHBoxLayout();
    QLabel *notifyGraceLabel = new QLabel("Окно опоздания повтора, минут:", notifyWidget);
    notifyGraceLabel->setStyleSheet("color: #aaaaaa; font-size: 12px;");
    QSpinBox *notifyGraceSpin = new QSpinBox(notifyWidget);
    notifyGraceSpin->setRange(1, 1440);
    notifyGraceSpin->setValue(m_settingManager->GetEndNotifyTaskValue());
    notifyGraceSpin->setSuffix(" мин");
    notifyGraceSpin->setToolTip("Сколько минут после запланированного времени разрешено отправить запоздалое уведомление");
    connect(notifyGraceSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        m_settingManager->SetEndNotifyTaskValue(value);
    });
    notifyGraceLayout->addWidget(notifyGraceLabel);
    notifyGraceLayout->addWidget(notifyGraceSpin);
    notifyGraceLayout->addStretch();

    notifyLayout->addWidget(notifyLabel);
    notifyLayout->addWidget(notifyCheck);
    notifyLayout->addLayout(notifyGraceLayout);

    // 4. Задачи (скрытие выполненных)
    bool hideCompleted = m_settingManager->GetHideCompletedTasks();
    QWidget *tasksSettingsWidget = new QWidget(settingsContent);
    QVBoxLayout *tasksSettingsLayout = new QVBoxLayout(tasksSettingsWidget);
    tasksSettingsLayout->setContentsMargins(0, 0, 0, 5);

    QLabel *tasksSettingsLabel = new QLabel("Задачи", tasksSettingsWidget);
    tasksSettingsLabel->setStyleSheet("color: white; font-size: 14px; font-weight: 500;");

    QCheckBox *hideCompletedCheck = new QCheckBox(tasksSettingsWidget);
    hideCompletedCheck->setText("Скрывать выполненные задачи");
    hideCompletedCheck->setChecked(hideCompleted);
    connect(hideCompletedCheck, &QCheckBox::toggled, this, [this](bool value){
        m_settingManager->SetHideCompletedTasks(value);
        UpdateListTask();
    });

    tasksSettingsLayout->addWidget(tasksSettingsLabel);
    tasksSettingsLayout->addWidget(hideCompletedCheck);

    // 5. Скрытие категорий (панель вкладок)
    QWidget *catTabsWidget = new QWidget(settingsContent);
    QVBoxLayout *catTabsMainLayout = new QVBoxLayout(catTabsWidget);
    catTabsMainLayout->setContentsMargins(0, 0, 0, 5);

    QLabel *catTabsLabel = new QLabel("Отображение категорий (вкладки)", catTabsWidget);
    catTabsLabel->setStyleSheet("color: white; font-size: 14px; font-weight: 500;");

    QLabel *catTabsHint = new QLabel("Снимите галочку, чтобы скрыть вкладку категории:", catTabsWidget);
    catTabsHint->setStyleSheet("color: #aaaaaa; font-size: 12px;");

    QWidget *catTabsContainer = new QWidget(catTabsWidget);
    m_categoryTabsLayout = new QVBoxLayout(catTabsContainer);
    m_categoryTabsLayout->setContentsMargins(5, 2, 0, 2);
    m_categoryTabsLayout->setSpacing(4);

    catTabsMainLayout->addWidget(catTabsLabel);
    catTabsMainLayout->addWidget(catTabsHint);
    catTabsMainLayout->addWidget(catTabsContainer);

    // 6. Скрытие категорий из вкладки "Все"
    QWidget *catAllWidget = new QWidget(settingsContent);
    QVBoxLayout *catAllMainLayout = new QVBoxLayout(catAllWidget);
    catAllMainLayout->setContentsMargins(0, 0, 0, 5);

    QLabel *catAllLabel = new QLabel("Отображение в категории «Все»", catAllWidget);
    catAllLabel->setStyleSheet("color: white; font-size: 14px; font-weight: 500;");

    QLabel *catAllHint = new QLabel("Снимите галочку, чтобы скрыть задачи категории из «Все»:", catAllWidget);
    catAllHint->setStyleSheet("color: #aaaaaa; font-size: 12px;");

    QWidget *catAllContainer = new QWidget(catAllWidget);
    m_categoryAllLayout = new QVBoxLayout(catAllContainer);
    m_categoryAllLayout->setContentsMargins(5, 2, 0, 2);
    m_categoryAllLayout->setSpacing(4);

    catAllMainLayout->addWidget(catAllLabel);
    catAllMainLayout->addWidget(catAllHint);
    catAllMainLayout->addWidget(catAllContainer);

    layout->addWidget(label);
    layout->addWidget(dbWidget);
    layout->addWidget(opacityWidget);
    layout->addWidget(notifyWidget);
    layout->addWidget(tasksSettingsWidget);
    layout->addWidget(catTabsWidget);
    layout->addWidget(catAllWidget);
    layout->addStretch();
}

void MainWindow::UpdateCategorySettings()
{
    if (!m_categoryTabsLayout || !m_categoryAllLayout) return;

    // Очистить текущие чекбоксы
    QLayoutItem *item;
    while ((item = m_categoryTabsLayout->takeAt(0)) != nullptr) {
        if (item->widget()) delete item->widget();
        delete item;
    }
    while ((item = m_categoryAllLayout->takeAt(0)) != nullptr) {
        if (item->widget()) delete item->widget();
        delete item;
    }

    QSet<int> hiddenTabs = m_settingManager->GetHiddenCategoryIds();
    QSet<int> hiddenAll = m_settingManager->GetHiddenFromAllCategoryIds();

    if (m_projects.isEmpty()) {
        QLabel *emptyTabs = new QLabel("Нет созданных категорий", settingsContent);
        emptyTabs->setStyleSheet("color: #888888; font-size: 12px;");
        m_categoryTabsLayout->addWidget(emptyTabs);

        QLabel *emptyAll = new QLabel("Нет созданных категорий", settingsContent);
        emptyAll->setStyleSheet("color: #888888; font-size: 12px;");
        m_categoryAllLayout->addWidget(emptyAll);
        return;
    }

    for (const projects &p : m_projects) {
        // Чекбокс для показа вкладки
        QCheckBox *cbTab = new QCheckBox(p.name, settingsContent);
        cbTab->setChecked(!hiddenTabs.contains(p.id));
        connect(cbTab, &QCheckBox::toggled, this, [this, projectId = p.id](bool checked) {
            m_settingManager->SetCategoryHidden(projectId, !checked);
            UpdateProjectTabs();
            UpdateListTask();
        });
        m_categoryTabsLayout->addWidget(cbTab);

        // Чекбокс для отображения в "Все"
        QCheckBox *cbAll = new QCheckBox(p.name, settingsContent);
        cbAll->setChecked(!hiddenAll.contains(p.id));
        connect(cbAll, &QCheckBox::toggled, this, [this, projectId = p.id](bool checked) {
            m_settingManager->SetCategoryHiddenFromAll(projectId, !checked);
            UpdateListTask();
        });
        m_categoryAllLayout->addWidget(cbAll);
    }
}

void MainWindow::loadStyle()
{
    QFile file(":/style.qss");
    if (file.open(QFile::ReadOnly)) {
        QString styleSheet = QLatin1String(file.readAll());
        this->setStyleSheet(styleSheet);
        file.close();
    }
}

void MainWindow::UpdateSettings()
{
    m_dbmanager->UpdateSettings(m_settings);

    int x = m_settingManager->GetPosWindowX();
    int y = m_settingManager->GetPosWindowY();
    int w = m_settingManager->GetWindowWidth();
    int h = m_settingManager->GetWindowHeight();

    QScreen *screen = QGuiApplication::primaryScreen();
    QRect screenGeometry = screen ? screen->availableGeometry() : QRect(0, 0, 800, 600);

    if (x <= 0 && y <= 0) {
        // Центр экрана по умолчанию
        x = screenGeometry.x() + (screenGeometry.width() - w) / 2;
        y = screenGeometry.y() + (screenGeometry.height() - h) / 2;
    }
    move(x, y);
    resize(w, h);

    int opacity = m_settingManager->GetOpacityApp();
    setWindowOpacity(opacity / 100.0);

    m_notify = m_settingManager->GetNotify();

    UpdateCategorySettings();
}

void MainWindow::onAddTaskButtonOnClick()
{
    if(inputContainer->isVisible()) {
        inputContainer->setVisible(false);
    } else {
        loadProjectsAddComboBox();
        taskInput->clear();
        labelInput->clear();
        deadlineInput->setDateTime(QDateTime::currentDateTime().addDays(1));
        if (repeatCombo) repeatCombo->setCurrentIndex(0);
        if (repeatModeCombo) {
            repeatModeCombo->setCurrentIndex(1);
            repeatModeCombo->setVisible(false);
        }
        if (repeatTimeEdit) repeatTimeEdit->setTime(QTime::currentTime());
        if (repeatDayOfMonthSpin) repeatDayOfMonthSpin->setValue(QDate::currentDate().day());
        if (repeatDayOfWeekCombo) repeatDayOfWeekCombo->setCurrentIndex(QDate::currentDate().dayOfWeek() - 1);
        if (repeatDetailsWidget) repeatDetailsWidget->setVisible(false);
        inputContainer->setVisible(true);
        taskInput->setFocus();
    }
}

void MainWindow::onAddTaskButtonToDBOnClick()
{
    QString catText = categoryCombo->currentText().trimmed();
    int projectId = -1;
    if (!catText.isEmpty()) {
        projectId = m_dbmanager->GetFindProjectOrCreateID(catText);
    }

    task addtask;
    addtask.title = taskInput->text().trimmed();
    addtask.project_id = projectId;
    addtask.tags = labelInput->text().trimmed();
    addtask.deadline = deadlineInput->dateTime();

    int repeatIdx = repeatCombo ? repeatCombo->currentIndex() : 0;
    addtask.repeat_type = repeatIdx;
    QString repeatVal;
    if (repeatIdx == 5) { // Каждый день
        repeatVal = repeatTimeEdit ? repeatTimeEdit->time().toString("HH:mm") : "12:00";
    } else if (repeatIdx == 6) { // Каждую неделю
        int dayOfWeek = repeatDayOfWeekCombo ? repeatDayOfWeekCombo->currentData().toInt() : 1;
        QString tStr = repeatTimeEdit ? repeatTimeEdit->time().toString("HH:mm") : "12:00";
        repeatVal = QString("%1;%2").arg(dayOfWeek).arg(tStr);
    } else if (repeatIdx == 7) { // Каждый месяц
        int dayOfMonth = repeatDayOfMonthSpin ? repeatDayOfMonthSpin->value() : 1;
        QString tStr = repeatTimeEdit ? repeatTimeEdit->time().toString("HH:mm") : "12:00";
        repeatVal = QString("%1;%2").arg(dayOfMonth).arg(tStr);
    }
    const TaskRepeatMode repeatMode = repeatModeCombo
        ? static_cast<TaskRepeatMode>(repeatModeCombo->currentData().toInt())
        : TaskRepeatMode::AfterDeadline;
    addtask.repeat_value = repeatIdx == 0 ? QString() : EncodeTaskRepeatValue(repeatMode, repeatVal);
    addtask.last_notified = QDateTime();

    if (!addtask.title.isEmpty()) {
        if (m_dbmanager->AddTaskToDB(addtask) && m_telegramBot) {
            m_telegramBot->NotifyTaskCreated(addtask, catText.isEmpty() ? "Без категории" : catText);
        }
    }

    taskInput->clear();
    labelInput->clear();
    categoryCombo->setCurrentIndex(-1);
    categoryCombo->setEditText("");
    if (repeatCombo) repeatCombo->setCurrentIndex(0);
    if (repeatModeCombo) {
        repeatModeCombo->setCurrentIndex(1);
        repeatModeCombo->setVisible(false);
    }
    if (repeatDetailsWidget) repeatDetailsWidget->setVisible(false);
    inputContainer->setVisible(false);
    UpdateAllList();
}

void MainWindow::UpdateAllList()
{
    UpdateProjectTabs();
    UpdateListTask();
    loadProjectsAddComboBox();
    UpdateCategorySettings();
}

void MainWindow::UpdateProjectTabs()
{
    // Очищаем старые кнопки
    QLayoutItem *item;
    while ((item = tabsLayout->takeAt(0)) != nullptr) {
        if (item->widget()) delete item->widget();
        delete item;
    }
    const auto oldButtons = m_filterGroup->buttons();
    for (QAbstractButton *btn : oldButtons) {
        m_filterGroup->removeButton(btn);
    }

    // Кнопка "Все" — btnIndex = 0
    QPushButton *btnAll = new QPushButton("Все", this);
    btnAll->setCheckable(true);
    btnAll->setObjectName("projectTab");
    m_filterGroup->addButton(btnAll, 0);
    tabsLayout->addWidget(btnAll);

    m_dbmanager->UpdateProjects(m_projects);

    QSet<int> hiddenTabs = m_settingManager->GetHiddenCategoryIds();
    bool currentSelectedVisible = (m_currentProjectId == -1);

    for (int i = 0; i < m_projects.size(); i++) {
        if (hiddenTabs.contains(m_projects[i].id))
            continue;

        QPushButton *btn = new QPushButton(m_projects[i].name, this);
        btn->setCheckable(true);
        btn->setObjectName("projectTab");
        m_filterGroup->addButton(btn, i + 1);
        tabsLayout->addWidget(btn);

        if (m_currentProjectId == m_projects[i].id) {
            btn->setChecked(true);
            currentSelectedVisible = true;
        }
    }

    if (!currentSelectedVisible || m_currentProjectId == -1) {
        m_currentProjectId = -1;
        btnAll->setChecked(true);
    }

    if (m_filterGroup) {
        const QList<QAbstractButton*> buttons = m_filterGroup->buttons();
        for (QAbstractButton *btn : buttons) {
            if (btn) {  // Проверка на nullptr
                btn->installEventFilter(this);
            }
        }
    }

    tabsLayout->addStretch();
}

void MainWindow::UpdateListTask(bool updateDb)
{
    if (updateDb)
        m_dbmanager->UpdateTasks(m_task, m_currentProjectId);

    while (scrollLayout->count() > 1) {
        QLayoutItem* item = scrollLayout->takeAt(0); // Берем самый верхний элемент
        if (item->widget()) {
            delete item->widget(); // Удаляем сам виджет
        }
        delete item; // Удаляем обертку (layout item)
    }

    bool hideCompleted = m_settingManager->GetHideCompletedTasks();
    QSet<int> hiddenFromAll = m_settingManager->GetHiddenFromAllCategoryIds();

    // 3. Создаем новые виджеты на основе данных из m_task
    for (const task &t : m_task) {
        if (hideCompleted && t.is_completed)
            continue;

        if (m_currentProjectId == -1) {
            // Во вкладке "Все" пропускаем задачи скрытых категорий
            if (t.project_id != -1 && hiddenFromAll.contains(t.project_id))
                continue;
        } else {
            // В конкретной вкладке отображаем только задачи этой категории
            if (t.project_id != m_currentProjectId)
                continue;
        }

        // Создаем наш кастомный виджет
        taskItem *item = new taskItem(t, m_dbmanager, m_scrollContent);

        connect(item, &taskItem::updateRequested, this, &MainWindow::UpdateAllList);
        connect(item, &taskItem::orderChanged, this, &MainWindow::onTaskOrderChanged);

        // Вставляем его в Layout
        scrollLayout->insertWidget(scrollLayout->count() - 1, item); // перед stretch
    }
}

void MainWindow::loadProjectsAddComboBox()
{
    QString prevText = categoryCombo->currentText().trimmed();
    categoryCombo->clear();

    QVector<QString> names = m_dbmanager->GetListNameProjects();
    for (const QString &n : names)
    {
        if (!n.trimmed().isEmpty())
            categoryCombo->addItem(n.trimmed());
    }

    if (!prevText.isEmpty()) {
        int idx = categoryCombo->findText(prevText, Qt::MatchFixedString);
        if (idx >= 0) {
            categoryCombo->setCurrentIndex(idx);
        } else {
            categoryCombo->setEditText(prevText);
        }
    } else {
        categoryCombo->setCurrentIndex(-1);
        categoryCombo->setEditText("");
    }
}

bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (!obj || !event) {
        return QMainWindow::eventFilter(obj, event);
    }

    // ===== ОБРАБОТКА ПЕРЕМЕЩЕНИЯ ОКНА =====
    if (obj->objectName() == "appTitle") {
        if (event->type() == QEvent::MouseButtonPress) {
            QMouseEvent *mouseEvent = dynamic_cast<QMouseEvent*>(event);
            if (mouseEvent && mouseEvent->button() == Qt::LeftButton) {
                m_dragging = true;
                m_dragPos = mouseEvent->globalPosition().toPoint() - frameGeometry().topLeft();
                return true;
            }
            if (mouseEvent && mouseEvent->button() == Qt::RightButton) {
                ShowAirTaskContextMenu(mouseEvent->globalPosition().toPoint());
            }
        }
        else if (event->type() == QEvent::MouseMove && m_dragging) {
            QMouseEvent *mouseEvent = dynamic_cast<QMouseEvent*>(event);
            if (mouseEvent) {
                move(mouseEvent->globalPosition().toPoint() - m_dragPos);
                return true;
            }
        }
        else if (event->type() == QEvent::MouseButtonRelease && m_dragging) {
            m_dragging = false;
            QPoint pos = frameGeometry().topLeft();

            m_settingManager->SetWindowPos(pos.x(), pos.y());

            return true;
        }
    }

    // ===== ОБРАБОТКА ПРАВОГО КЛИКА НА КНОПКАХ ФИЛЬТРА =====
    if (event->type() == QEvent::MouseButtonPress) {
        QMouseEvent *mouseEvent = dynamic_cast<QMouseEvent*>(event);

        if (mouseEvent && mouseEvent->button() == Qt::RightButton) {
            QAbstractButton *btn = qobject_cast<QAbstractButton*>(obj);

            if (btn && m_filterGroup) {
                if (m_filterGroup->buttons().contains(btn)) {
                    int btnId = m_filterGroup->id(btn);
                    ShowProjectContextMenu(btnId, mouseEvent->globalPosition().toPoint());
                    return true;
                }
            }
        }
    }

    // Для всех остальных событий вызываем стандартную обработку
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::ShowDatePickerPopup()
{
    QDialog *popup = new QDialog(this);
    popup->setWindowFlags(Qt::Popup);
    popup->setFixedWidth(300);

    QVBoxLayout *layout = new QVBoxLayout(popup);
    layout->setContentsMargins(8, 8, 8, 8);

    // Календарь
    QCalendarWidget *calendar = new QCalendarWidget(popup);
    calendar->setSelectedDate(deadlineInput->date());
    layout->addWidget(calendar);

    // Выбор времени
    QHBoxLayout *timeLayout = new QHBoxLayout();
    QLabel *timeLabel = new QLabel("Время:", popup);
    QTimeEdit *timeEdit = new QTimeEdit(popup);
    timeEdit->setTime(deadlineInput->time());
    timeEdit->setDisplayFormat("HH:mm");
    timeLayout->addWidget(timeLabel);
    timeLayout->addWidget(timeEdit);
    layout->addLayout(timeLayout);

    // Кнопка подтверждения
    QPushButton *btnOk = new QPushButton("Готово", popup);
    layout->addWidget(btnOk);

    connect(btnOk, &QPushButton::clicked, [=]() {
        QDateTime selected;
        selected.setDate(calendar->selectedDate());
        selected.setTime(timeEdit->time());
        deadlineInput->setDateTime(selected);
        popup->close();
    });

    // Показываем под кнопкой-календарём
    QPoint pos = btnCalendar->mapToGlobal(QPoint(0, btnCalendar->height()));
    popup->move(pos);
    popup->exec();
}

void MainWindow::ShowProjectContextMenu(int btnId, const QPoint &pos)
{
    QMenu contextMenu;

    contextMenu.addAction("Удалить", [this, btnId]() {
        // Удаление проекта
        int projectId = (btnId == 0) ? -1 : m_projects[btnId - 1].id;

        m_dbmanager->DeleteProjectFromDB(projectId);
        UpdateAllList();
    });

    contextMenu.exec(pos);
}

void MainWindow::ShowAirTaskContextMenu(const QPoint &pos)
{
    QMenu contextMenu;

    contextMenu.addAction("Свернуть", [this]() {
        this->hideWindow();
    });

    contextMenu.addAction("Выход", [this]() {
        this->saveWindowState(!this->isVisible() || this->isMinimized());
        QCoreApplication::quit();
    });

    contextMenu.exec(pos);
}

QList<taskItem*> MainWindow::collectVisibleTaskItems() const
{
    QList<taskItem*> items;
    if (!scrollLayout) return items;

    for (int i = 0; i < scrollLayout->count() - 1; ++i) {
        QLayoutItem *li = scrollLayout->itemAt(i);
        if (!li || !li->widget()) continue;
        if (auto *w = qobject_cast<taskItem*>(li->widget()))
            items.append(w);
    }
    return items;
}

void MainWindow::onTaskOrderChanged()
{
    ReorderTasks(collectVisibleTaskItems(), m_currentProjectId);
}

void MainWindow::ReorderTasks(QList<taskItem*> items, int orderProjectId)
{
    std::sort(items.begin(), items.end(), taskItemYLessThan);

    for (int i = 0; i < items.size(); i++) {
        taskItem *w = items[i];
        if (!w) continue;
        m_dbmanager->SetTaskOrder(w->taskId(), orderProjectId, i);
    }

    m_dbmanager->NormalizeTaskOrder(orderProjectId);
    UpdateListTask();
}

setting MainWindow::GetSettingByKey(QString key)
{
    for(setting s : m_settings)
    {
        if(s.SKey == key) return s;
    }

    return {};
}

namespace {

bool repeatModeAllows(TaskRepeatMode mode, bool beforeDeadline)
{
    if (mode == TaskRepeatMode::BeforeAndAfter) return true;
    if (beforeDeadline) return mode == TaskRepeatMode::BeforeDeadline;
    return mode == TaskRepeatMode::AfterDeadline;
}

bool isSameRepeatOccurrence(const QDateTime &left, const QDateTime &right)
{
    return left.isValid() && right.isValid() &&
           left.date() == right.date() &&
           left.time().hour() == right.time().hour() &&
           left.time().minute() == right.time().minute();
}

QDateTime makeLocalDateTime(const QDate &date, const QTime &time)
{
    return QDateTime(date, time);
}

}

MainWindow::RepeatNotificationDue MainWindow::GetRepeatNotificationDue(const task &t,
                                                                         const QDateTime &now) const
{
    RepeatNotificationDue result;
    if (t.repeat_type < 1 || t.repeat_type > 7) return result;

    const TaskRepeatMode mode = GetTaskRepeatMode(t.repeat_value);
    const QString scheduleValue = GetTaskRepeatScheduleValue(t.repeat_value);
    const bool hasDeadline = t.deadline.isValid();
    const bool beforeDeadline = hasDeadline && now < t.deadline;

    if (t.repeat_type <= 4) {
        const int intervalMinutes = t.repeat_type == 1 ? 10
            : t.repeat_type == 2 ? 30
            : t.repeat_type == 3 ? 60
            : 180;

        if (hasDeadline && !repeatModeAllows(mode, beforeDeadline)) return result;

        // A task with both phases receives one transition reminder at the
        // deadline even if the previous pre-deadline reminder was recent.
        const bool crossedDeadline = hasDeadline && !beforeDeadline &&
            t.last_notified.isValid() && t.last_notified < t.deadline;
        if (hasDeadline && !beforeDeadline &&
            (mode == TaskRepeatMode::AfterDeadline || mode == TaskRepeatMode::BeforeAndAfter) &&
            (!t.last_notified.isValid() || crossedDeadline)) {
            result.due = true;
            result.occurrence = now;
            return result;
        }

        if (!t.last_notified.isValid() || t.last_notified.secsTo(now) >= intervalMinutes * 60) {
            result.due = true;
            result.occurrence = now;
        }
        return result;
    }

    QStringList parts = scheduleValue.split(';');
    QTime targetTime;
    QDate occurrenceDate = now.date();

    if (t.repeat_type == 5) {
        targetTime = QTime::fromString(scheduleValue, "HH:mm");
    } else if (t.repeat_type == 6) {
        const int targetDay = parts.value(0).toInt();
        targetTime = QTime::fromString(parts.value(1), "HH:mm");
        if (targetDay < 1 || targetDay > 7) return result;
        occurrenceDate = now.date().addDays(targetDay - now.date().dayOfWeek());
    } else {
        bool dayOk = false;
        const int requestedDay = parts.value(0).toInt(&dayOk);
        targetTime = QTime::fromString(parts.value(1), "HH:mm");
        if (!dayOk || requestedDay < 1 || requestedDay > 31) return result;
        const int actualDay = qMin(requestedDay, QDate(now.date().year(), now.date().month(), 1).daysInMonth());
        occurrenceDate = QDate(now.date().year(), now.date().month(), actualDay);
    }

    if (!targetTime.isValid() || !occurrenceDate.isValid()) return result;
    const QDateTime occurrence = makeLocalDateTime(occurrenceDate, targetTime);
    if (occurrence > now) return result;

    const int graceMinutes = m_settingManager ? m_settingManager->GetEndNotifyTaskValue() : 30;
    if (occurrence.secsTo(now) > graceMinutes * 60) return result;

    if (hasDeadline) {
        const bool occurrenceBeforeDeadline = occurrence < t.deadline;
        if (!repeatModeAllows(mode, occurrenceBeforeDeadline)) return result;
    }

    if (isSameRepeatOccurrence(t.last_notified, occurrence)) return result;

    result.due = true;
    result.occurrence = occurrence;
    return result;
}

void MainWindow::CheckDeadlines()
{
    if (!m_notify)
    {
        UpdateListTask(false);
        return;
    }

    QDateTime now = QDateTime::currentDateTime();
    QList<int> minutes = {60, 30, 0};

    for(const task t : m_task)
    {
        if (t.is_completed) continue;

        // 1. Стандартная обработка (По стандарту - 0)
        if (t.repeat_type == 0)
        {
            if (!t.deadline.isValid()) continue;

            int minuteLeft = now.secsTo(t.deadline) / 60;

            for (int minute : minutes)
            {
                if (m_notifiedTasks[t.id].contains(minute)) continue;

                if(minuteLeft <= minute && minuteLeft > minute - 10)
                {
                    QString mes;

                    if (minute == 0)
                        mes = QString("«%1» — дедлайн сейчас!").arg(t.title);
                    else
                        mes = QString("«%1» через %2 мин").arg(t.title).arg(minute);

                    SendMesToNotifiers(mes, t.project_id);
                    m_notifiedTasks[t.id].insert(minute);
                }
            }
        }
        else {
            if (m_pendingRepeatNotifications.contains(t.id)) continue;

            const RepeatNotificationDue due = GetRepeatNotificationDue(t, now);
            if (!due.due || !m_telegramBot) continue;

            QString mes = QString("🔔 Напоминание: «%1»").arg(t.title);
            if (t.deadline.isValid()) {
                mes += QString(" (до %1)").arg(t.deadline.toString("dd.MM.yyyy HH:mm"));
            }

            m_pendingRepeatNotifications.insert(t.id);
            const int taskId = t.id;
            const QDateTime occurrence = due.occurrence;
            const bool queued = m_telegramBot->SendTaskReminder(
                "AirTask", mes, t.project_id,
                [this, taskId, occurrence](bool delivered) {
                    m_pendingRepeatNotifications.remove(taskId);
                    if (!delivered || !m_dbmanager->UpdateTaskLastNotified(taskId, occurrence)) {
                        return;
                    }
                    for (task &currentTask : m_task) {
                        if (currentTask.id == taskId) {
                            currentTask.last_notified = occurrence;
                            break;
                        }
                    }
                    UpdateListTask(false);
                });

            if (!queued) {
                m_pendingRepeatNotifications.remove(t.id);
            } else {
                // Tray and console remain useful, but they no longer decide
                // whether the Telegram repeat was successfully delivered.
                for (INotifier *notifier : m_notifiers) {
                    if (notifier && notifier != m_telegramBot) {
                        notifier->ShowMessage("AirTask", mes, t.project_id);
                    }
                }
            }
        }
    }
    UpdateListTask(false);
}

void MainWindow::UpdateAllTimer()
{
    UpdateAllList();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_settingManager && !isMinimized() && !isMaximized()) {
        m_settingManager->SetWindowSize(width(), height());
    }
}

// Полиморфный вызов: MainWindow не знает, куда именно уйдут уведомления (в трей, в консоль, в телеграм).
// Он просто обращается к интерфейсу INotifier, а C++ сам вызывает нужный метод класса-наследника!
void MainWindow::SendMesToNotifiers(const QString &mes, int projectId)
{
    for (INotifier *notifier : m_notifiers) {
        notifier->ShowMessage("AirTask", mes, projectId);
    }
}

void MainWindow::onTelegramButtonOnClick()
{
    if (!m_telegramDialog) {
        m_telegramDialog = new TelegramDialog(m_telegramBot, m_settingManager, m_dbmanager, this);
    }
    m_telegramDialog->show();
    m_telegramDialog->raise();
    m_telegramDialog->activateWindow();
}

#if defined(Q_OS_WIN)
bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType == "windows_generic_MSG") {
        MSG *msg = static_cast<MSG*>(message);
        if (msg->message == WM_NCHITTEST) {
            const int borderMargin = 8;
            POINT pt = { GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
            RECT rc;
            GetWindowRect(reinterpret_cast<HWND>(winId()), &rc);

            bool left = (pt.x >= rc.left && pt.x < rc.left + borderMargin);
            bool right = (pt.x < rc.right && pt.x >= rc.right - borderMargin);
            bool top = (pt.y >= rc.top && pt.y < rc.top + borderMargin);
            bool bottom = (pt.y < rc.bottom && pt.y >= rc.bottom - borderMargin);

            if (top && left) { *result = HTTOPLEFT; return true; }
            if (top && right) { *result = HTTOPRIGHT; return true; }
            if (bottom && left) { *result = HTBOTTOMLEFT; return true; }
            if (bottom && right) { *result = HTBOTTOMRIGHT; return true; }
            if (left) { *result = HTLEFT; return true; }
            if (right) { *result = HTRIGHT; return true; }
            if (top) { *result = HTTOP; return true; }
            if (bottom) { *result = HTBOTTOM; return true; }
        }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif


