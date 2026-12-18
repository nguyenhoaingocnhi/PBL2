#pragma once

#include "Student.h"
#include "Tutor.h"
#include "TutoringClass.h"
#include "Vector.h"

#include <string>
#include <string_view>

using namespace std;

class FileManager {
public:
    // Tất cả các tệp của một lần chạy phải thuộc cùng bộ dữ liệu.
    static void setDataDirectory(string dir);
    static string dataPath(string filename);
    static bool saveTextFile(string filename, string_view content);
    static Vector<string> splitString(string text, char delimiter);

    // Bên gọi chịu trách nhiệm giải phóng các đối tượng sau khi sử dụng.
    static Vector<Student*> loadStudents();
    static Vector<Tutor*> loadTutors();
    static Vector<TutoringClass*> loadClasses();

    static void saveStudents(Vector<Student*>& students);
    static void saveTutors(Vector<Tutor*>& tutors);
    static void saveClasses(Vector<TutoringClass*>& classes);

    // Khi ghép lớp, cần lưu lớp mới và trạng thái của cả hai hồ sơ cùng lúc.
    static bool saveAll(Vector<Student*>& students, Vector<Tutor*>& tutors,
                        Vector<TutoringClass*>& classes);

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
    static bool writeFileAtomically(string path, string_view content);
};
