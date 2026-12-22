#pragma once

#include "Student.h"
#include "Trash.h"
#include "Tutor.h"
#include "TutoringClass.h"
#include "Vector.h"

#include <optional>
#include <string>
#include <string_view>

using namespace std;

class FileManager {
public:
    // Bắt đầu phiên nạp mới. Sau lỗi khôi phục, phải nạp lại toàn bộ
    // danh sách trong phiên này trước khi tiếp tục chỉnh sửa.
    static void setDataDirectory(string dir);
    static string dataPath(string filename);
    static bool saveTextFile(string filename, string_view content);
    static Vector<string> splitString(string text, char delimiter);

    // Bên gọi chịu trách nhiệm giải phóng các đối tượng sau khi sử dụng.
    static Vector<Student*> loadStudents();
    static Vector<Tutor*> loadTutors();
    static Vector<TutoringClass*> loadClasses();

    // Bảo vệ cả ba danh sách đã nạp và sổ thu của cùng phiên đăng nhập.
    static bool protectLoadedFiles();
    static bool readContractFile(string& text, string& error);

    // Trả về bản sao để giao diện không phải giữ con trỏ vào dữ liệu lưu trữ.
    static Vector<Student> deletedStudents();
    static Vector<Tutor> deletedTutors();
    static Vector<TutoringClass> lockedClasses();
    static Vector<TutoringClass> deletedClasses();  // Tên cũ của lockedClasses().
    // Với Kind::Class, giữ chỗ cho cả lớp khóa mới và lớp đã xóa theo định dạng cũ.
    static Vector<string> deletedIds(Trash::Kind kind);

    static void saveStudents(Vector<Student*>& students);
    static void saveTutors(Vector<Tutor*>& tutors);
    static void saveClasses(Vector<TutoringClass*>& classes);

    // Khi hợp đồng thay đổi theo lớp, cả bốn tệp dùng chung một giao dịch.
    static bool saveAll(Vector<Student*>& students, Vector<Tutor*>& tutors,
                        Vector<TutoringClass*>& classes, const Trash::Change* change = nullptr,
                        const optional<string>& contracts = nullopt);

    // Giữ chỗ cho mã yêu cầu cũ để tránh cấp lại khi tạo lớp.
    static Vector<string> legacyRequestIds();

    static bool validateAdminLogin(string username, string password);
    static bool changeAdminPassword(string username, string oldPassword, string newPassword);

    // Nếu đọc thiếu dữ liệu hoặc phục hồi thất bại, chương trình sẽ chặn ghi đè.
    static int skippedLineCount();
    static string storageError();
    static bool recoverIfNeeded();
    static string recoveryError();

private:
    static bool writeFileAtomically(string path, string_view content, bool checkSession = false);
};
